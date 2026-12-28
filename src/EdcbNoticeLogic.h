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

} // namespace edcbnotice

#endif
