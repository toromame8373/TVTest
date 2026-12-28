// Pure decision logic for the single-tuner recording popup and the
// crash Issue link. No Windows / TVTest dependencies so it can be
// unit-tested standalone.
#ifndef TVTEST_EDCB_NOTICE_LOGIC_H
#define TVTEST_EDCB_NOTICE_LOGIC_H

#include <cstdint>
#include <string>

namespace edcbnotice {

// A recording handed over to EDCB, in epoch-like seconds (any
// consistent clock works; the caller uses local FILETIME seconds).
struct ReserveWindow {
	long long start = 0;
	long long stop = 0;
	int networkID = 0;
	int transportStreamID = 0;
	int serviceID = 0;
	bool notified = false;	// popup already shown for this reserve
};

inline bool IsReserveActive(long long now, const ReserveWindow &r)
{
	return r.start <= now && now < r.stop;
}

// Same physical channel (same transport stream). Service-level
// differences inside one TS do not need a tuner change.
inline bool IsSameChannel(const ReserveWindow &r,
		int networkID, int transportStreamID)
{
	if (r.transportStreamID == 0 || transportStreamID == 0)
		return false;
	if (r.transportStreamID != transportStreamID)
		return false;
	// NetworkID 0 means unknown; do not treat it as a mismatch.
	return r.networkID == 0 || networkID == 0
		|| r.networkID == networkID;
}

struct PopupSettings {
	bool enabled = true;
	int tunerCount = 1;		// physical tuners available for recording
	bool separateTuner = false;	// viewing tuner excluded from recording
	long long cooldownSeconds = 300;
};

// Single-tuner conflict applies only when there is exactly one
// tuner and viewing shares it with recording.
inline bool IsSingleTunerConflict(const PopupSettings &s)
{
	return s.enabled && !s.separateTuner && s.tunerCount <= 1;
}

// Viewing tries to move to another channel while a handed-over
// recording is active on the only tuner: block and notify.
inline bool ShouldBlockChannelChange(long long now,
		const ReserveWindow &r, int targetNetworkID,
		int targetTransportStreamID, const PopupSettings &s)
{
	if (!IsSingleTunerConflict(s))
		return false;
	if (!IsReserveActive(now, r))
		return false;
	return !IsSameChannel(r, targetNetworkID, targetTransportStreamID);
}

// Recording start forces the tuner away from the viewing channel:
// notify once per reserve.
inline bool ShouldNotifyForcedChange(long long now,
		const ReserveWindow &r, int viewingNetworkID,
		int viewingTransportStreamID, bool viewingKnown,
		const PopupSettings &s)
{
	if (!IsSingleTunerConflict(s) || r.notified)
		return false;
	if (!IsReserveActive(now, r))
		return false;
	if (!viewingKnown)
		return true;
	return !IsSameChannel(r, viewingNetworkID, viewingTransportStreamID);
}

// Cooldown across different reserves / repeated attempts.
// lastShown < 0 means never shown.
inline bool CooldownElapsed(long long now, long long lastShown,
		long long cooldownSeconds)
{
	if (lastShown < 0)
		return true;
	if (cooldownSeconds <= 0)
		return true;
	return now - lastShown >= cooldownSeconds;
}

// ---- Crash Issue link ----

inline std::string PercentEncode(const std::string &in)
{
	static const char Hex[] = "0123456789ABCDEF";
	std::string out;
	out.reserve(in.size() * 3);
	for (unsigned char c : in) {
		const bool unreserved =
			(c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')
			|| (c >= '0' && c <= '9')
			|| c == '-' || c == '_' || c == '.' || c == '~';
		if (unreserved) {
			out += static_cast<char>(c);
		} else {
			out += '%';
			out += Hex[c >> 4];
			out += Hex[c & 0x0F];
		}
	}
	return out;
}

// Environment specs for the crash Issue body. Only used when the
// user explicitly turns the checkbox on (default off).
struct EnvironmentInfo {
	std::string bonDriverName;	// may contain a path; reduced to file name
	std::string cpuName;
	std::string osVersion;
	std::string memoryGB;
	std::string tvtestVersion;
	std::string recordBackend;	// "edcb" / "internal"
	std::string tunerSharing;	// "shared" / "exclusive" / "separate"
};

// File name only: strips any directory part (both separators).
inline std::string BaseNameOnly(const std::string &path)
{
	const std::string::size_type pos = path.find_last_of("\\/");
	return pos == std::string::npos ? path : path.substr(pos + 1);
}

// One line, no control characters, bounded length. Keeps user
// names / paths / serials out even if a field unexpectedly
// contains them on a following line.
inline std::string SanitizeField(const std::string &in)
{
	std::string out;
	for (char c : in) {
		if (c == '\r' || c == '\n')
			break;
		if (static_cast<unsigned char>(c) < 0x20)
			continue;
		out += c;
		if (out.size() >= 128)
			break;
	}
	// Trim trailing spaces.
	while (!out.empty() && out.back() == ' ')
		out.pop_back();
	return out;
}

inline std::string BuildEnvironmentSection(const EnvironmentInfo &e)
{
	std::string s = "## Environment\n";
	auto add = [&s](const char *label, const std::string &value) {
		const std::string v = SanitizeField(value);
		if (!v.empty())
			s += std::string("- ") + label + ": " + v + "\n";
	};
	add("BonDriver", BaseNameOnly(e.bonDriverName));
	add("CPU", e.cpuName);
	add("OS", e.osVersion);
	add("Memory", e.memoryGB);
	add("TVTest", e.tvtestVersion);
	add("RecordBackend", e.recordBackend);
	add("TunerSharing", e.tunerSharing);
	return s;
}

// Builds a GitHub "new issue" URL with a prefilled title/body.
// Only the exception code / name, app version and platform are
// included; no paths, user names, serials or module lists.
// Inputs are UTF-8. The page is only opened; nothing is sent.
inline std::string BuildCrashIssueUrl(const std::string &repoUrl,
		const std::string &version, const std::string &platform,
		uint32_t exceptionCode, const std::string &exceptionName,
		const std::string &environmentSection = std::string())
{
	char code[16];
	// Avoid printf dependency issues in the pure header.
	static const char Hex[] = "0123456789abcdef";
	code[0] = '0'; code[1] = 'x';
	for (int i = 0; i < 8; i++)
		code[2 + i] = Hex[(exceptionCode >> (28 - i * 4)) & 0x0F];
	code[10] = '\0';

	const std::string title =
		"Crash: " + exceptionName + " (" + code + ") ver." + version;
	const std::string body =
		"## What happened\n"
		"(please describe what you were doing)\n\n"
		"## Crash info\n"
		"- Version: " + version + "\n"
		"- Platform: " + platform + "\n"
		"- Exception: " + exceptionName + " (" + code + ")\n\n"
		"Details are in the .exception.log file next to the exe.\n"
		+ (environmentSection.empty()
			? std::string()
			: std::string("\n") + environmentSection);
	return repoUrl + "/issues/new?title=" + PercentEncode(title)
		+ "&body=" + PercentEncode(body);
}

// ---- Detailed error reports ----
// Where an operation failed, as far as it can be determined.
// Unknown is reported honestly instead of guessing a cause.
enum class ErrorStage {
	Unknown,
	DriverFileNotFound,	// DLL file / dependency not found
	DriverLoadFailed,	// DLL load failed (bitness, runtime, ...)
	DriverCreateFailed,	// CreateBonDriver failed
	TunerOpenFailed,	// IBonDriver::OpenTuner returned error
	TunerNotOpened,
	AlreadyOpened,
	SetChannelFailed,	// IBonDriver::SetChannel returned error
	Pending,		// previous request still running
	PhysicalDriverDenied,	// blocked by the one-place policy
	EdcbResolveFailed,	// host name resolution
	EdcbConnectRefused,
	EdcbConnectTimeout,
	EdcbConnectFailed,	// other connect errors
	EdcbSendFailed,
	EdcbNoResponse,		// recv failed / timed out / closed
	EdcbBadResponse,	// malformed response
	EdcbRejected,		// server returned non-success
};

inline const char *ErrorStageLabel(ErrorStage stage)
{
	switch (stage) {
	case ErrorStage::DriverFileNotFound: return "ドライバファイルが見つからない";
	case ErrorStage::DriverLoadFailed: return "DLL読み込み失敗";
	case ErrorStage::DriverCreateFailed: return "BonDriver作成失敗（CreateBonDriver）";
	case ErrorStage::TunerOpenFailed: return "チューナーオープン失敗（OpenTuner）";
	case ErrorStage::TunerNotOpened: return "チューナーが開かれていない";
	case ErrorStage::AlreadyOpened: return "既に開かれている";
	case ErrorStage::SetChannelFailed: return "選局失敗（SetChannel）";
	case ErrorStage::Pending: return "前回の処理が完了していない";
	case ErrorStage::PhysicalDriverDenied: return "物理BonDriver直接使用の禁止";
	case ErrorStage::EdcbResolveFailed: return "接続先の名前解決失敗";
	case ErrorStage::EdcbConnectRefused: return "接続拒否";
	case ErrorStage::EdcbConnectTimeout: return "接続タイムアウト";
	case ErrorStage::EdcbConnectFailed: return "接続失敗";
	case ErrorStage::EdcbSendFailed: return "送信失敗";
	case ErrorStage::EdcbNoResponse: return "応答なし／受信失敗";
	case ErrorStage::EdcbBadResponse: return "応答形式が不正";
	case ErrorStage::EdcbRejected: return "EDCBが受け付けなかった";
	default: return "段階不明";
	}
}

inline const char *ErrorStageHint(ErrorStage stage)
{
	switch (stage) {
	case ErrorStage::DriverFileNotFound:
		return "BonDriverの置き場所とファイル名、必要なDLLが揃っているか確認してください。";
	case ErrorStage::DriverLoadFailed:
		return "TVTestとBonDriverのビット数（32/64）が合っているか、必要なランタイムが入っているか確認してください。";
	case ErrorStage::DriverCreateFailed:
	case ErrorStage::TunerOpenFailed:
		return "他のアプリがチューナーを掴んでいないか、共有サーバー（EDCB側）が起動しているか確認してください。";
	case ErrorStage::SetChannelFailed:
		return "チューナーが録画等で使用中でないか、チャンネル設定が合っているか確認してください。";
	case ErrorStage::Pending:
		return "少し待ってからもう一度試してください。";
	case ErrorStage::PhysicalDriverDenied:
		return "視聴はネットワーク系クライアントBonDriver経由にしてください。物理ドライバを使う場合はiniで AllowPhysicalBonDriver=1 を明示してください。";
	case ErrorStage::EdcbResolveFailed:
		return "iniの EdcbHost の指定を確認してください。";
	case ErrorStage::EdcbConnectRefused:
	case ErrorStage::EdcbConnectTimeout:
	case ErrorStage::EdcbConnectFailed:
		return "EDCB（EpgTimerSrv）が起動しているか、EdcbHost/EdcbPort とEDCB側のネットワーク接続許可・アクセス制御を確認してください。";
	case ErrorStage::EdcbNoResponse:
	case ErrorStage::EdcbSendFailed:
		return "EDCBが応答しているか、接続先がEDCBのCtrlCmdポートか確認してください。";
	case ErrorStage::EdcbRejected:
		return "EDCB側の予約設定やチューナー空き状況を確認してください。";
	default:
		return "ログを確認してください。原因は特定できていません。";
	}
}

// Classify a LibISDB error_code by category name and value.
// BonDriverSourceFilter::ErrorCode order: Success, NotLoaded,
// AlreadyLoaded, CreateBonDriverFailed, TunerOpenFailed,
// TunerNotOpened, TunerAlreadyOpened, SetChannelFailed, Pending.
// system category values are Win32 error codes.
inline ErrorStage ClassifyBonDriverError(
		const std::string &category, int value)
{
	if (category == "BonDriverSourceFilter") {
		switch (value) {
		case 1: return ErrorStage::DriverLoadFailed;	// NotLoaded
		case 2: return ErrorStage::AlreadyOpened;	// AlreadyLoaded
		case 3: return ErrorStage::DriverCreateFailed;
		case 4: return ErrorStage::TunerOpenFailed;
		case 5: return ErrorStage::TunerNotOpened;
		case 6: return ErrorStage::AlreadyOpened;
		case 7: return ErrorStage::SetChannelFailed;
		case 8: return ErrorStage::Pending;
		default: return ErrorStage::Unknown;
		}
	}
	if (category == "system") {
		switch (value) {
		case 2:		// ERROR_FILE_NOT_FOUND
		case 3:		// ERROR_PATH_NOT_FOUND
		case 126:	// ERROR_MOD_NOT_FOUND
			return ErrorStage::DriverFileNotFound;
		case 193:	// ERROR_BAD_EXE_FORMAT
		case 14001:	// ERROR_SXS_CANT_GEN_ACTCTX
			return ErrorStage::DriverLoadFailed;
		default:
			return ErrorStage::Unknown;
		}
	}
	return ErrorStage::Unknown;
}

// Classify a Winsock error (WSAGetLastError / getaddrinfo).
inline ErrorStage ClassifyWinsockError(int wsaCode, bool resolvePhase)
{
	if (resolvePhase)
		return ErrorStage::EdcbResolveFailed;
	switch (wsaCode) {
	case 10061: return ErrorStage::EdcbConnectRefused;	// WSAECONNREFUSED
	case 10060: return ErrorStage::EdcbConnectTimeout;	// WSAETIMEDOUT
	case 10051:	// WSAENETUNREACH
	case 10065:	// WSAEHOSTUNREACH
	case 10050:	// WSAENETDOWN
		return ErrorStage::EdcbConnectFailed;
	case 10054:	// WSAECONNRESET
	case 10053:	// WSAECONNABORTED
		return ErrorStage::EdcbNoResponse;
	default:
		return ErrorStage::EdcbConnectFailed;
	}
}

// Replace path-like tokens (containing a separator) with their
// file name, so dialogs never show full paths.
inline std::string ScrubPaths(const std::string &in)
{
	std::string out;
	std::string token;
	auto flush = [&out, &token]() {
		if (token.find_first_of("\\/") != std::string::npos)
			out += BaseNameOnly(token);
		else
			out += token;
		token.clear();
	};
	for (char c : in) {
		if (c == ' ' || c == '\t' || c == '"' || c == '\''
				|| c == '(' || c == ')' || c == '\r' || c == '\n') {
			flush();
			out += c;
		} else {
			token += c;
		}
	}
	flush();
	return out;
}

struct ErrorReport {
	std::string operation;	// what was being attempted
	ErrorStage stage = ErrorStage::Unknown;
	std::string target;	// BonDriver file name / host:port
	std::string codeText;	// error code / return value, if known
	std::string detail;	// original error text (paths scrubbed)
};

inline std::string BuildErrorReportText(const ErrorReport &r)
{
	std::string s = r.operation + "に失敗しました。\n\n";
	s += "段階: ";
	s += ErrorStageLabel(r.stage);
	s += "\n";
	if (!r.target.empty())
		s += "対象: " + SanitizeField(BaseNameOnly(r.target)) + "\n";
	if (!r.codeText.empty())
		s += "エラーコード: " + SanitizeField(r.codeText) + "\n";
	if (!r.detail.empty())
		s += "詳細: " + ScrubPaths(r.detail) + "\n";
	s += "\n次に確認すること: ";
	s += ErrorStageHint(r.stage);
	s += "\n";
	return s;
}

} // namespace edcbnotice

#endif
