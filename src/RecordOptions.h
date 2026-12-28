/*
  TVTest
  Copyright(c) 2008-2020 DBCTRADO

  This program is free software; you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation; either version 2 of the License, or
  (at your option) any later version.

  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.

  You should have received a copy of the GNU General Public License
  along with this program; if not, write to the Free Software
  Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
*/


#ifndef TVTEST_RECORD_OPTIONS_H
#define TVTEST_RECORD_OPTIONS_H


#include "Options.h"
#include "Record.h"


namespace TVTest
{

	class CRecordOptions
		: public COptions
	{
		CFilePath m_SaveFolder;
		CFilePath m_FileName{TEXT("Record_%date%-%time%.ts")};
		bool m_fConfirmChannelChange = true;
		bool m_fConfirmExit = true;
		bool m_fConfirmStop = false;
		bool m_fConfirmStopStatusBarOnly = false;
		bool m_fAlertLowFreeSpace = true;
		unsigned int m_LowFreeSpaceThreshold = 2048;
		bool m_fShowRemainTime = false;
		int m_StatusBarRecordCommand;
		CRecordingSettings m_Settings;
		// Recording backend: "edcb" delegates all recording to EDCB
		// (EpgTimerSrv) in the background; "internal" keeps the
		// built-in recorder.
		String m_RecordBackend{TEXT("edcb")};
		String m_EdcbHost{TEXT("127.0.0.1")};
		unsigned int m_EdcbPort = 4510;
		unsigned int m_EdcbTimeoutMs = 15000;
		bool m_fEdcbFallbackInternal = false;
		unsigned int m_EdcbDefaultDurationMinutes = 60;
		// Physical tuner sharing between viewing (TVTest) and
		// recording (EDCB): "exclusive" releases the driver before
		// recording starts, "shared" assumes a sharing driver
		// (BonDriverProxy / Mirakurun etc.), "separate" assumes
		// different physical tuners.
		String m_EdcbTunerSharing{TEXT("shared")};
		unsigned int m_EdcbReleaseLeadSeconds = 60;
		bool m_fEdcbReopenAfterRecord = true;
		unsigned int m_EdcbReopenDelaySeconds = 30;
		// Physical BonDrivers live in one place only (the EDCB side).
		// TVTest viewing goes through a network client BonDriver.
		// Direct use of a physical BonDriver is denied unless
		// AllowPhysicalBonDriver=1 is set explicitly.
		bool m_fAllowPhysicalBonDriver = false;
		// Single-tuner recording popup: when only one tuner is
		// shared between viewing and EDCB recording, notify (and
		// refuse the channel change) instead of silently losing
		// the viewing channel.
		unsigned int m_EdcbTunerCount = 1;
		bool m_fEdcbSingleTunerPopup = true;
		unsigned int m_EdcbPopupCooldownSeconds = 300;
		// Crash dialog: offer opening a prefilled Issue page in
		// the fork repository. Environment specs are included
		// only when the checkbox is on (default off).
		bool m_fCrashIssuePrompt = true;
		bool m_fCrashIssueIncludeEnvironment = false;
		String m_AllowedBonDriverPatterns{
			TEXT("Proxy,Mirakurun,TCP,UDP,Pipe,Spinel,Network,Remote")};

		std::vector<String> m_WritePluginList;

	// CBasicDialog
		INT_PTR DlgProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam) override;

	public:
		enum {
			UPDATE_RECORDINGSETTINGS = 0x00000001UL,
		};

		CRecordOptions();
		~CRecordOptions();

	// COptions
		bool Apply(DWORD Flags) override;

	// CSettingsBase
		bool ReadSettings(CSettings &Settings) override;
		bool WriteSettings(CSettings &Settings) override;

	// CBasicDialog
		bool Create(HWND hwndOwner) override;

	// CRecordOptions
		bool SetSaveFolder(LPCTSTR pszFolder);
		LPCTSTR GetSaveFolder() const { return m_SaveFolder.c_str(); }
		LPCTSTR GetFileName() const { return m_FileName.c_str(); }
		bool GetFilePath(LPTSTR pszFileName, int MaxLength) const;
		bool GenerateFilePath(CFilePath *pFilePath, LPCTSTR *ppszErrorMessage = nullptr) const;
		bool ConfirmChannelChange(HWND hwndOwner) const;
		bool ConfirmServiceChange(HWND hwndOwner, const CRecordManager *pRecordManager) const;
		bool ConfirmStop(HWND hwndOwner) const;
		bool ConfirmStatusBarStop(HWND hwndOwner) const;
		bool ConfirmExit(HWND hwndOwner, const CRecordManager *pRecordManager) const;
		const CRecordingSettings &GetRecordingSettings() const { return m_Settings; }
		bool GetAlertLowFreeSpace() const { return m_fAlertLowFreeSpace; }
		ULONGLONG GetLowFreeSpaceThresholdBytes() const
		{
			return static_cast<ULONGLONG>(m_LowFreeSpaceThreshold) * (1024 * 1024);
		}
		bool IsTimeShiftRecordingEnabled() const { return m_Settings.m_fEnableTimeShift; }
		bool EnableTimeShiftRecording(bool fEnable);
		void SetShowRemainTime(bool fShow) { m_fShowRemainTime = fShow; }
		bool GetShowRemainTime() const { return m_fShowRemainTime; }
		int GetStatusBarRecordCommand() const { return m_StatusBarRecordCommand; }
		bool IsEdcbBackend() const { return m_RecordBackend == TEXT("edcb"); }
		const String &GetRecordBackend() const { return m_RecordBackend; }
		const String &GetEdcbTunerSharing() const { return m_EdcbTunerSharing; }
		const String &GetEdcbHost() const { return m_EdcbHost; }
		unsigned int GetEdcbPort() const { return m_EdcbPort; }
		unsigned int GetEdcbTimeoutMs() const { return m_EdcbTimeoutMs; }
		bool GetEdcbFallbackInternal() const { return m_fEdcbFallbackInternal; }
		unsigned int GetEdcbDefaultDurationMinutes() const { return m_EdcbDefaultDurationMinutes; }
		bool IsEdcbExclusiveTuner() const { return m_EdcbTunerSharing == TEXT("exclusive"); }
		unsigned int GetEdcbReleaseLeadSeconds() const { return m_EdcbReleaseLeadSeconds; }
		bool GetEdcbReopenAfterRecord() const { return m_fEdcbReopenAfterRecord; }
		unsigned int GetEdcbReopenDelaySeconds() const { return m_EdcbReopenDelaySeconds; }
		bool GetAllowPhysicalBonDriver() const { return m_fAllowPhysicalBonDriver; }
		const String &GetAllowedBonDriverPatterns() const { return m_AllowedBonDriverPatterns; }
		bool IsAllowedBonDriver(LPCTSTR pszFileName) const;
		unsigned int GetEdcbTunerCount() const { return m_EdcbTunerCount; }
		bool GetEdcbSingleTunerPopup() const { return m_fEdcbSingleTunerPopup; }
		unsigned int GetEdcbPopupCooldownSeconds() const { return m_EdcbPopupCooldownSeconds; }
		bool GetCrashIssuePrompt() const { return m_fCrashIssuePrompt; }
		bool GetCrashIssueIncludeEnvironment() const { return m_fCrashIssueIncludeEnvironment; }
		bool IsEdcbSeparateTuner() const { return m_EdcbTunerSharing == TEXT("separate"); }
	};

} // namespace TVTest


#endif
