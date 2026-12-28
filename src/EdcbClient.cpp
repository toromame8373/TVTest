/*
  TVTest
  Copyright(c) 2008-2020 DBCTRADO

  This program is free software; you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation; either version 2 of the License, or
  (at your option) any later version.
*/

#include "stdafx.h"
#include "TVTest.h"
#include "EdcbClient.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include "Common/DebugDef.h"


namespace TVTest
{

namespace
{

class CWinsockInit
{
	bool m_fInitialized = false;

public:
	CWinsockInit()
	{
		WSADATA wsa;
		m_fInitialized = ::WSAStartup(MAKEWORD(2, 2), &wsa) == 0;
	}
	~CWinsockInit()
	{
		if (m_fInitialized)
			::WSACleanup();
	}
	bool IsInitialized() const { return m_fInitialized; }
};

bool SendAll(SOCKET Sock, const std::vector<uint8_t> &Data, int *pWsaError)
{
	size_t Sent = 0;
	while (Sent < Data.size()) {
		const int Result = ::send(
			Sock, reinterpret_cast<const char *>(Data.data() + Sent),
			static_cast<int>(Data.size() - Sent), 0);
		if (Result == SOCKET_ERROR || Result == 0) {
			*pWsaError = ::WSAGetLastError();
			return false;
		}
		Sent += static_cast<size_t>(Result);
	}
	return true;
}

bool RecvAll(SOCKET Sock, uint8_t *pData, size_t Size, int *pWsaError)
{
	size_t Received = 0;
	while (Received < Size) {
		const int Result = ::recv(
			Sock, reinterpret_cast<char *>(pData + Received),
			static_cast<int>(Size - Received), 0);
		if (Result == SOCKET_ERROR || Result == 0) {
			*pWsaError = Result == SOCKET_ERROR ? ::WSAGetLastError() : 0;
			return false;
		}
		Received += static_cast<size_t>(Result);
	}
	return true;
}

// Sends one command and reads the response payload.
bool Transact(
	SOCKET Sock, const std::vector<uint8_t> &Request,
	std::vector<uint8_t> *pResponse, String *pError,
	EdcbErrorInfo *pErrorInfo)
{
	int WsaError = 0;
	if (!SendAll(Sock, Request, &WsaError)) {
		*pError = TEXT("EDCBへの送信に失敗しました。");
		pErrorInfo->Stage = edcbnotice::ErrorStage::EdcbSendFailed;
		pErrorInfo->Code = WsaError;
		return false;
	}
	uint8_t Head[8];
	if (!RecvAll(Sock, Head, sizeof(Head), &WsaError)) {
		*pError = TEXT("EDCBから応答がありません。");
		pErrorInfo->Stage = WsaError == WSAETIMEDOUT
			? edcbnotice::ErrorStage::EdcbConnectTimeout
			: edcbnotice::ErrorStage::EdcbNoResponse;
		pErrorInfo->Code = WsaError;
		return false;
	}
	uint32_t Param = 0, DataSize = 0;
	if (!edcbcore::ParseResponseHeader(Head, &Param, &DataSize)
			|| DataSize > 64 * 1024 * 1024) {
		*pError = TEXT("EDCBの応答形式が不正です。");
		pErrorInfo->Stage = edcbnotice::ErrorStage::EdcbBadResponse;
		pErrorInfo->Code = static_cast<int>(Param);
		return false;
	}
	pResponse->resize(DataSize);
	if (DataSize > 0 && !RecvAll(Sock, pResponse->data(), DataSize, &WsaError)) {
		*pError = TEXT("EDCBの応答受信に失敗しました。");
		pErrorInfo->Stage = edcbnotice::ErrorStage::EdcbNoResponse;
		pErrorInfo->Code = WsaError;
		return false;
	}
	if (Param != edcbcore::kCmdSuccess) {
		*pError = TEXT("EDCBが予約を受け付けませんでした。");
		pErrorInfo->Stage = edcbnotice::ErrorStage::EdcbRejected;
		pErrorInfo->Code = static_cast<int>(Param);
		return false;
	}
	return true;
}

} // namespace


bool EdcbAddReserve(
	const String &Host, unsigned int Port, unsigned int TimeoutMs,
	const edcbcore::Reserve &Program, String *pError,
	EdcbErrorInfo *pErrorInfo)
{
	String Error;
	if (pError == nullptr)
		pError = &Error;
	pError->clear();
	EdcbErrorInfo ErrorInfo;
	if (pErrorInfo == nullptr)
		pErrorInfo = &ErrorInfo;
	*pErrorInfo = EdcbErrorInfo();

	CWinsockInit Winsock;
	if (!Winsock.IsInitialized()) {
		*pError = TEXT("Winsockを初期化できません。");
		pErrorInfo->Code = ::WSAGetLastError();
		return false;
	}

	// Host is a narrow string in the settings file; convert for getaddrinfo.
	std::string HostA;
	{
		const int Length = ::WideCharToMultiByte(
			CP_UTF8, 0, Host.c_str(), -1, nullptr, 0, nullptr, nullptr);
		if (Length <= 1) {
			*pError = TEXT("EDCBの接続先が指定されていません。");
			pErrorInfo->Stage = edcbnotice::ErrorStage::EdcbResolveFailed;
			return false;
		}
		HostA.resize(static_cast<size_t>(Length));
		::WideCharToMultiByte(
			CP_UTF8, 0, Host.c_str(), -1, &HostA[0], Length, nullptr, nullptr);
		HostA.resize(static_cast<size_t>(Length - 1));
	}
	char szPort[16];
	::sprintf_s(szPort, "%u", Port);

	addrinfo Hints{};
	Hints.ai_family = AF_UNSPEC;
	Hints.ai_socktype = SOCK_STREAM;
	Hints.ai_protocol = IPPROTO_TCP;
	addrinfo *pAddr = nullptr;
	const int GaiResult = ::getaddrinfo(HostA.c_str(), szPort, &Hints, &pAddr);
	if (GaiResult != 0 || pAddr == nullptr) {
		*pError = TEXT("EDCBの接続先を解決できません。");
		pErrorInfo->Stage = edcbnotice::ClassifyWinsockError(GaiResult, true);
		pErrorInfo->Code = GaiResult;
		return false;
	}

	SOCKET Sock = INVALID_SOCKET;
	int ConnectError = 0;
	for (addrinfo *p = pAddr; p != nullptr; p = p->ai_next) {
		Sock = ::socket(p->ai_family, p->ai_socktype, p->ai_protocol);
		if (Sock == INVALID_SOCKET)
			continue;
		DWORD Timeout = TimeoutMs;
		::setsockopt(Sock, SOL_SOCKET, SO_RCVTIMEO,
			reinterpret_cast<const char *>(&Timeout), sizeof(Timeout));
		::setsockopt(Sock, SOL_SOCKET, SO_SNDTIMEO,
			reinterpret_cast<const char *>(&Timeout), sizeof(Timeout));
		if (::connect(Sock, p->ai_addr, static_cast<int>(p->ai_addrlen)) == 0)
			break;
		ConnectError = ::WSAGetLastError();
		::closesocket(Sock);
		Sock = INVALID_SOCKET;
	}
	::freeaddrinfo(pAddr);
	if (Sock == INVALID_SOCKET) {
		*pError = TEXT("EDCBに接続できません。");
		pErrorInfo->Stage =
			edcbnotice::ClassifyWinsockError(ConnectError, false);
		pErrorInfo->Code = ConnectError;
		return false;
	}

	bool fOK = false;
	std::vector<uint8_t> Response;
	edcbcore::Reserve Reserve;
	if (Transact(Sock, edcbcore::BuildGetDefaultReserveRequest(), &Response, pError, pErrorInfo)
			&& edcbcore::ParseReserveResponse(Response.data(), Response.size(), &Reserve)) {
		// Keep the server's recording settings preset; fill program fields.
		Reserve.title = Program.title;
		Reserve.startTime = Program.startTime;
		Reserve.durationSecond = Program.durationSecond;
		Reserve.stationName = Program.stationName;
		Reserve.originalNetworkID = Program.originalNetworkID;
		Reserve.transportStreamID = Program.transportStreamID;
		Reserve.serviceID = Program.serviceID;
		Reserve.eventID = Program.eventID;
		Reserve.comment = Program.comment;
		Reserve.reserveID = 0;
		Reserve.startTimeEpg = Program.startTimeEpg;
		Reserve.reserveStatus = 0;
		Reserve.recFileNameList.clear();
		fOK = Transact(Sock, edcbcore::BuildAddReserveRequest(Reserve), &Response, pError, pErrorInfo);
	} else if (pError->empty()) {
		*pError = TEXT("EDCBの既定予約を取得できません。");
		pErrorInfo->Stage = edcbnotice::ErrorStage::EdcbBadResponse;
	}

	::closesocket(Sock);
	return fOK;
}

} // namespace TVTest
