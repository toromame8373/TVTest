// Standalone unit test for src/EdcbNoticeLogic.h
// Build: g++ -std=c++17 -I src tools/test_edcb_notice.cpp -o /tmp/test_edcb_notice
#include <cassert>
#include <cstdio>
#include <string>
#include "EdcbNoticeLogic.h"

using namespace edcbnotice;

int main()
{
	ReserveWindow r;
	r.start = 1000; r.stop = 2000;
	r.networkID = 32736; r.transportStreamID = 1234; r.serviceID = 5678;
	PopupSettings s;	// enabled, 1 tuner, shared, cooldown 300

	// Active window
	assert(IsReserveActive(1000, r));
	assert(IsReserveActive(1999, r));
	assert(!IsReserveActive(2000, r));
	assert(!IsReserveActive(999, r));

	// Channel change to another TS during recording: blocked
	assert(ShouldBlockChannelChange(1500, r, 32737, 9999, s));
	// Same TS (different service): allowed
	assert(!ShouldBlockChannelChange(1500, r, 32736, 1234, s));
	// Unknown network id but same TS: allowed
	assert(!ShouldBlockChannelChange(1500, r, 0, 1234, s));
	// Before / after recording: allowed
	assert(!ShouldBlockChannelChange(500, r, 32737, 9999, s));
	assert(!ShouldBlockChannelChange(2500, r, 32737, 9999, s));
	// Multiple tuners / separate / disabled: allowed
	PopupSettings multi = s; multi.tunerCount = 2;
	assert(!ShouldBlockChannelChange(1500, r, 32737, 9999, multi));
	PopupSettings sep = s; sep.separateTuner = true;
	assert(!ShouldBlockChannelChange(1500, r, 32737, 9999, sep));
	PopupSettings off = s; off.enabled = false;
	assert(!ShouldBlockChannelChange(1500, r, 32737, 9999, off));

	// Forced change notification: once per reserve
	assert(ShouldNotifyForcedChange(1500, r, 32737, 9999, true, s));
	assert(!ShouldNotifyForcedChange(1500, r, 32736, 1234, true, s));
	assert(ShouldNotifyForcedChange(1500, r, 0, 0, false, s));
	ReserveWindow done = r; done.notified = true;
	assert(!ShouldNotifyForcedChange(1500, done, 32737, 9999, true, s));

	// Cooldown
	assert(CooldownElapsed(1500, -1, 300));
	assert(!CooldownElapsed(1500, 1400, 300));
	assert(CooldownElapsed(1700, 1400, 300));
	assert(CooldownElapsed(1500, 1499, 0));

	// Percent encoding
	assert(PercentEncode("a b/c?d=e&f") == "a%20b%2Fc%3Fd%3De%26f");
	assert(PercentEncode("Az09-_.~") == "Az09-_.~");

	// Crash issue URL: contains code/version, no raw spaces/newlines
	const std::string url = BuildCrashIssueUrl(
		"https://github.com/toromame8373/TVTest",
		"0.10.0", "x64", 0xC0000005u, "Access violation");
	assert(url.rfind("https://github.com/toromame8373/TVTest/issues/new?title=", 0) == 0);
	assert(url.find("0xc0000005") != std::string::npos);
	assert(url.find(' ') == std::string::npos);
	assert(url.find('\n') == std::string::npos);
	assert(url.find("%0A") != std::string::npos);

	// Environment section: path reduced to file name, extra
	// lines (where a user name / path could hide) dropped.
	EnvironmentInfo env;
	env.bonDriverName = "C:\\Users\\someone\\BonDriver_Proxy.dll";
	env.cpuName = "Example CPU 1234\nUser: someone";
	env.osVersion = "Windows 11 (10.0.22631)";
	env.memoryGB = "16 GB";
	env.tvtestVersion = "0.10.0 (edcb-recording)";
	env.recordBackend = "edcb";
	env.tunerSharing = "shared";
	const std::string section = BuildEnvironmentSection(env);
	assert(section.find("BonDriver_Proxy.dll") != std::string::npos);
	assert(section.find("someone") == std::string::npos);
	assert(section.find("C:") == std::string::npos);
	assert(section.find("Example CPU 1234") != std::string::npos);
	assert(BaseNameOnly("a/b/BonDriver_TCP.dll") == "BonDriver_TCP.dll");
	assert(BaseNameOnly("BonDriver_TCP.dll") == "BonDriver_TCP.dll");

	// URL without environment (checkbox off, the default) must
	// not contain environment data; with it, it must.
	const std::string urlOff = BuildCrashIssueUrl(
		"https://github.com/toromame8373/TVTest",
		"0.10.0", "x64", 0xC0000005u, "Access violation");
	assert(urlOff.find("BonDriver") == std::string::npos);
	assert(urlOff.find("Environment") == std::string::npos);
	const std::string urlOn = BuildCrashIssueUrl(
		"https://github.com/toromame8373/TVTest",
		"0.10.0", "x64", 0xC0000005u, "Access violation", section);
	assert(urlOn.find("BonDriver_Proxy.dll") != std::string::npos);
	assert(urlOn.find("someone") == std::string::npos);

	// Error stage classification
	assert(ClassifyBonDriverError("BonDriverSourceFilter", 4) == ErrorStage::TunerOpenFailed);
	assert(ClassifyBonDriverError("BonDriverSourceFilter", 3) == ErrorStage::DriverCreateFailed);
	assert(ClassifyBonDriverError("BonDriverSourceFilter", 7) == ErrorStage::SetChannelFailed);
	assert(ClassifyBonDriverError("BonDriverSourceFilter", 99) == ErrorStage::Unknown);
	assert(ClassifyBonDriverError("system", 126) == ErrorStage::DriverFileNotFound);
	assert(ClassifyBonDriverError("system", 193) == ErrorStage::DriverLoadFailed);
	assert(ClassifyBonDriverError("generic", 1) == ErrorStage::Unknown);
	assert(ClassifyWinsockError(10061, false) == ErrorStage::EdcbConnectRefused);
	assert(ClassifyWinsockError(10060, false) == ErrorStage::EdcbConnectTimeout);
	assert(ClassifyWinsockError(11001, true) == ErrorStage::EdcbResolveFailed);
	assert(ClassifyWinsockError(10054, false) == ErrorStage::EdcbNoResponse);

	// Report text: operation/stage/target/code/hint, no full path
	ErrorReport rep;
	rep.operation = "チューナーを開くこと";
	rep.stage = ErrorStage::TunerOpenFailed;
	rep.target = "C:\\Users\\someone\\BonDriver_Proxy.dll";
	rep.codeText = "BonDriverSourceFilter:4";
	rep.detail = "\"C:\\Users\\someone\\BonDriver_Proxy.dll\" が読み込めません。";
	const std::string text = BuildErrorReportText(rep);
	assert(text.find("チューナーを開くこと") != std::string::npos);
	assert(text.find("チューナーオープン失敗") != std::string::npos);
	assert(text.find("BonDriver_Proxy.dll") != std::string::npos);
	assert(text.find("someone") == std::string::npos);
	assert(text.find("C:") == std::string::npos);
	assert(text.find("次に確認すること") != std::string::npos);

	// Unknown stage is stated honestly
	ErrorReport unk;
	unk.operation = "録画を開始すること";
	const std::string unkText = BuildErrorReportText(unk);
	assert(unkText.find("段階不明") != std::string::npos);
	assert(unkText.find("特定できていません") != std::string::npos);

	std::puts("all edcb notice tests passed");
	return 0;
}
