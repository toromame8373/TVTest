/*
  TVTest
  Copyright(c) 2008-2020 DBCTRADO

  This program is free software; you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation; either version 2 of the License, or
  (at your option) any later version.
*/

#ifndef TVTEST_EDCB_CLIENT_H
#define TVTEST_EDCB_CLIENT_H


#include "EdcbCore.h"
#include "EdcbNoticeLogic.h"


namespace TVTest
{

	// EDCB (EpgTimerSrv) CtrlCmd client.
	// Fetches the server's default reserve (recording settings preset),
	// fills in the program fields given by the caller, and registers it.
	// Returns false and sets *pError on failure; never falls back by itself.
	// Structured failure detail for the error dialog: which
	// stage failed and the Winsock / response code, if any.
	struct EdcbErrorInfo {
		edcbnotice::ErrorStage Stage = edcbnotice::ErrorStage::Unknown;
		int Code = 0;	// WSA error or response parameter
	};

	bool EdcbAddReserve(
		const String &Host, unsigned int Port, unsigned int TimeoutMs,
		const edcbcore::Reserve &Program, String *pError,
		EdcbErrorInfo *pErrorInfo = nullptr);

} // namespace TVTest


#endif
