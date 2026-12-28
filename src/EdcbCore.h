// EDCB (EpgTimerSrv) CtrlCmd protocol: pure serialization core.
// Wire format follows the public EDCB source (xtne6f/EDCB):
//   Common/CtrlCmdDef.h  - command ids, CMD_VER, CMD_SUCCESS
//   Common/CtrlCmdUtil.cpp - VALUE serialization (little endian,
//     size-prefixed structs/vectors/UTF-16 strings)
//   Common/SendCtrlCmd.cpp - 8-byte header (param DWORD + data size DWORD)
//   Common/StructDef.h   - RESERVE_DATA / REC_SETTING_DATA fields
// No sockets here; the plugin side does TCP. This header is unit-tested.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace edcbcore {

constexpr uint32_t kCmdGetReserve2 = 2012;  // CMD2_EPG_SRV_GET_RESERVE2
constexpr uint32_t kCmdAddReserve2 = 2013;  // CMD2_EPG_SRV_ADD_RESERVE2
constexpr uint16_t kCmdVersion = 5;         // CMD_VER
constexpr uint32_t kCmdSuccess = 1;         // CMD_SUCCESS
constexpr uint32_t kDefaultReserveId = 0x7FFFFFFF; // GET_RESERVE2: default reserve

struct SysTime {
    uint16_t year = 0, month = 0, dayOfWeek = 0, day = 0;
    uint16_t hour = 0, minute = 0, second = 0, milliseconds = 0;
};

struct RecFileSetInfo {
    std::wstring recFolder, writePlugIn, recNamePlugIn, recFileName;
};

struct RecSetting {
    uint8_t recMode = 0, priority = 0, tuijyuuFlag = 0;
    uint32_t serviceMode = 0;
    uint8_t pittariFlag = 0;
    std::wstring batFilePath;
    std::vector<RecFileSetInfo> recFolderList;
    uint8_t suspendMode = 0, rebootFlag = 0, useMargineFlag = 0;
    int32_t startMargine = 0, endMargine = 0;
    uint8_t continueRecFlag = 0, partialRecFlag = 0;
    uint32_t tunerID = 0;
    std::vector<RecFileSetInfo> partialRecFolder; // CMD_VER >= 2
};

struct Reserve {
    std::wstring title;
    SysTime startTime;
    uint32_t durationSecond = 0;
    std::wstring stationName;
    uint16_t originalNetworkID = 0, transportStreamID = 0, serviceID = 0, eventID = 0;
    std::wstring comment;
    uint32_t reserveID = 0; // 0 when registering
    uint8_t overlapMode = 0;
    SysTime startTimeEpg;
    RecSetting recSetting;
    uint32_t reserveStatus = 0;
    std::vector<std::wstring> recFileNameList; // CMD_VER >= 5
};

// ---- writer ----
struct Writer {
    std::vector<uint8_t> buf;
    void U8(uint8_t v) { buf.push_back(v); }
    void U16(uint16_t v) { buf.push_back((uint8_t)v); buf.push_back((uint8_t)(v >> 8)); }
    void U32(uint32_t v) { U16((uint16_t)v); U16((uint16_t)(v >> 16)); }
    void I32(int32_t v) { U32((uint32_t)v); }
    // wstring: DWORD total size (incl. size field) + UTF-16LE + NUL.
    // On Windows wchar_t is UTF-16; elsewhere convert code points
    // (incl. surrogate pairs) the same way EDCB's writer does.
    void Str(const std::wstring& s) {
        size_t units = 1; // NUL
        for (wchar_t c : s) units += (c >= 0x10000 && c < 0x110000) ? 2 : 1;
        U32((uint32_t)(4 + units * 2));
        for (wchar_t c : s) {
            uint32_t cp = (uint32_t)c;
            if (cp >= 0x10000 && cp < 0x110000) {
                U16((uint16_t)(0xD800 + (cp - 0x10000) / 0x400));
                U16((uint16_t)(0xDC00 + (cp - 0x10000) % 0x400));
            } else {
                U16((uint16_t)cp);
            }
        }
        U16(0);
    }
    void Time(const SysTime& t) {
        U16(t.year); U16(t.month); U16(t.dayOfWeek); U16(t.day);
        U16(t.hour); U16(t.minute); U16(t.second); U16(t.milliseconds);
    }
    // Struct/vector intro: DWORD total size placeholder, patched by EndIntro.
    size_t BeginIntro() { size_t at = buf.size(); U32(0); return at; }
    void EndIntro(size_t at) {
        uint32_t size = (uint32_t)(buf.size() - at);
        buf[at] = (uint8_t)size; buf[at + 1] = (uint8_t)(size >> 8);
        buf[at + 2] = (uint8_t)(size >> 16); buf[at + 3] = (uint8_t)(size >> 24);
    }
    template <class T, class F>
    void Vec(const std::vector<T>& v, F writeOne) {
        size_t at = BeginIntro();
        U32((uint32_t)v.size());
        for (auto& e : v) writeOne(e);
        EndIntro(at);
    }
    void RecFileSet(const RecFileSetInfo& v) {
        size_t at = BeginIntro();
        Str(v.recFolder); Str(v.writePlugIn); Str(v.recNamePlugIn); Str(v.recFileName);
        EndIntro(at);
    }
    void RecSettingData(const RecSetting& v, uint16_t ver) {
        size_t at = BeginIntro();
        U8(v.recMode); U8(v.priority); U8(v.tuijyuuFlag);
        U32(v.serviceMode);
        U8(v.pittariFlag);
        Str(v.batFilePath);
        Vec(v.recFolderList, [&](const RecFileSetInfo& e) { RecFileSet(e); });
        U8(v.suspendMode); U8(v.rebootFlag); U8(v.useMargineFlag);
        I32(v.startMargine); I32(v.endMargine);
        U8(v.continueRecFlag); U8(v.partialRecFlag);
        U32(v.tunerID);
        if (ver >= 2) Vec(v.partialRecFolder, [&](const RecFileSetInfo& e) { RecFileSet(e); });
        EndIntro(at);
    }
    void ReserveData(const Reserve& v, uint16_t ver) {
        size_t at = BeginIntro();
        Str(v.title);
        Time(v.startTime);
        U32(v.durationSecond);
        Str(v.stationName);
        U16(v.originalNetworkID); U16(v.transportStreamID);
        U16(v.serviceID); U16(v.eventID);
        Str(v.comment);
        U32(v.reserveID);
        U8(0); // presentFlag padding (writer always sends 0)
        U8(v.overlapMode);
        Str(L""); // old recFilePath padding
        Time(v.startTimeEpg);
        RecSettingData(v.recSetting, ver);
        U32(v.reserveStatus);
        if (ver >= 5) {
            Vec(v.recFileNameList, [&](const std::wstring& e) { Str(e); });
            U32(0); // padding
        }
        EndIntro(at);
    }
};

// ---- reader (bounds-checked) ----
struct Reader {
    const uint8_t* p;
    const uint8_t* end;
    bool ok = true;
    Reader(const uint8_t* data, size_t size) : p(data), end(data + size) {}
    size_t Remaining() const { return ok ? (size_t)(end - p) : 0; }
    uint8_t U8() { if (Remaining() < 1) { ok = false; return 0; } return *p++; }
    uint16_t U16() {
        if (Remaining() < 2) { ok = false; return 0; }
        uint16_t v = (uint16_t)(p[0] | (p[1] << 8)); p += 2; return v;
    }
    uint32_t U32() {
        if (Remaining() < 4) { ok = false; return 0; }
        uint32_t v = (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
                     ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
        p += 4; return v;
    }
    int32_t I32() { return (int32_t)U32(); }
    // Restrict reads to a size-prefixed block; returns false if it overruns.
    bool EnterBlock(Reader* sub) {
        uint32_t size = U32();
        if (!ok || size < 4 || size - 4 > Remaining()) { ok = false; return false; }
        *sub = Reader(p, size - 4);
        p += size - 4;
        return true;
    }
    std::wstring Str() {
        Reader sub(nullptr, 0);
        if (!EnterBlock(&sub)) return {};
        std::wstring out;
        while (sub.Remaining() >= 2) {
            uint16_t w = sub.U16();
            if (w == 0) break;
#if WCHAR_MAX > 0xFFFF
            if (w >= 0xD800 && w < 0xDC00 && sub.Remaining() >= 2) {
                uint16_t x = sub.U16();
                out.push_back((wchar_t)(0x10000 + (w - 0xD800) * 0x400 + (x - 0xDC00)));
                continue;
            }
#endif
            out.push_back((wchar_t)w);
        }
        if (!sub.ok) ok = false;
        return out;
    }
    SysTime Time() {
        SysTime t;
        t.year = U16(); t.month = U16(); t.dayOfWeek = U16(); t.day = U16();
        t.hour = U16(); t.minute = U16(); t.second = U16(); t.milliseconds = U16();
        return t;
    }
    template <class T, class F>
    std::vector<T> Vec(F readOne) {
        std::vector<T> out;
        Reader sub(nullptr, 0);
        if (!EnterBlock(&sub)) return out;
        uint32_t count = sub.U32();
        if (!sub.ok || count > 100000) { ok = false; return out; }
        for (uint32_t i = 0; i < count && sub.ok; i++) out.push_back(readOne(sub));
        if (!sub.ok) ok = false;
        return out;
    }
    RecFileSetInfo RecFileSet() {
        RecFileSetInfo v;
        Reader sub(nullptr, 0);
        if (!EnterBlock(&sub)) return v;
        v.recFolder = sub.Str(); v.writePlugIn = sub.Str();
        v.recNamePlugIn = sub.Str(); v.recFileName = sub.Str();
        if (!sub.ok) ok = false;
        return v;
    }
    RecSetting RecSettingData(uint16_t ver) {
        RecSetting v;
        Reader sub(nullptr, 0);
        if (!EnterBlock(&sub)) return v;
        v.recMode = sub.U8(); v.priority = sub.U8(); v.tuijyuuFlag = sub.U8();
        v.serviceMode = sub.U32();
        v.pittariFlag = sub.U8();
        v.batFilePath = sub.Str();
        v.recFolderList = sub.Vec<RecFileSetInfo>(
            [](Reader& r) { return r.RecFileSet(); });
        v.suspendMode = sub.U8(); v.rebootFlag = sub.U8(); v.useMargineFlag = sub.U8();
        v.startMargine = sub.I32(); v.endMargine = sub.I32();
        v.continueRecFlag = sub.U8(); v.partialRecFlag = sub.U8();
        v.tunerID = sub.U32();
        if (ver >= 2)
            v.partialRecFolder = sub.Vec<RecFileSetInfo>(
                [](Reader& r) { return r.RecFileSet(); });
        if (!sub.ok) ok = false;
        return v;
    }
    Reserve ReserveData(uint16_t ver) {
        Reserve v;
        Reader sub(nullptr, 0);
        if (!EnterBlock(&sub)) return v;
        v.title = sub.Str();
        v.startTime = sub.Time();
        v.durationSecond = sub.U32();
        v.stationName = sub.Str();
        v.originalNetworkID = sub.U16(); v.transportStreamID = sub.U16();
        v.serviceID = sub.U16(); v.eventID = sub.U16();
        v.comment = sub.Str();
        v.reserveID = sub.U32();
        sub.U8(); // padding
        v.overlapMode = sub.U8();
        sub.Str(); // padding
        v.startTimeEpg = sub.Time();
        v.recSetting = sub.RecSettingData(ver);
        v.reserveStatus = sub.U32();
        if (ver >= 5) {
            v.recFileNameList = sub.Vec<std::wstring>(
                [](Reader& r) { return r.Str(); });
            sub.U32(); // padding
        }
        if (!sub.ok) ok = false;
        return v;
    }
};

// ---- command framing: header = param DWORD + data size DWORD ----
inline std::vector<uint8_t> BuildCommand(uint32_t cmd, const std::vector<uint8_t>& payload) {
    Writer w;
    w.U32(cmd);
    w.U32((uint32_t)payload.size());
    w.buf.insert(w.buf.end(), payload.begin(), payload.end());
    return w.buf;
}

// GET_RESERVE2 with reserveID=0x7FFFFFFF returns the server's default
// RESERVE_DATA (recording settings preset). Clients fill in the program
// fields on top of it and send ADD_RESERVE2.
inline std::vector<uint8_t> BuildGetDefaultReserveRequest() {
    Writer payload;
    payload.U16(kCmdVersion);
    payload.U32(kDefaultReserveId);
    return BuildCommand(kCmdGetReserve2, payload.buf);
}

inline bool ParseReserveResponse(const uint8_t* data, size_t size, Reserve* out) {
    Reader r(data, size);
    uint16_t ver = r.U16();
    if (!r.ok || ver < 2) return false;
    *out = r.ReserveData(ver);
    return r.ok;
}

inline std::vector<uint8_t> BuildAddReserveRequest(const Reserve& reserve) {
    Writer payload;
    payload.U16(kCmdVersion);
    std::vector<Reserve> list{reserve};
    payload.Vec(list, [&](const Reserve& e) { payload.ReserveData(e, kCmdVersion); });
    return BuildCommand(kCmdAddReserve2, payload.buf);
}

// Response header check: param must be CMD_SUCCESS.
inline bool ParseResponseHeader(const uint8_t* head8, uint32_t* param, uint32_t* dataSize) {
    Reader r(head8, 8);
    *param = r.U32();
    *dataSize = r.U32();
    return r.ok;
}

// ---- program time guard ----
// startKey is YYYYMMDDHHMMSS (JST wall time). Returns epoch-like seconds
// via days-from-civil so comparisons work across month/year boundaries.
inline int64_t StartKeyToSeconds(uint64_t startKey) {
    int64_t y = (int64_t)(startKey / 10000000000ULL);
    int64_t m = (int64_t)((startKey / 100000000ULL) % 100);
    int64_t d = (int64_t)((startKey / 1000000ULL) % 100);
    int64_t hh = (int64_t)((startKey / 10000ULL) % 100);
    int64_t mm = (int64_t)((startKey / 100ULL) % 100);
    int64_t ss = (int64_t)(startKey % 100ULL);
    y -= m <= 2;
    int64_t era = (y >= 0 ? y : y - 399) / 400;
    int64_t yoe = y - era * 400;
    int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    int64_t days = era * 146097 + doe - 719468;
    return days * 86400 + hh * 3600 + mm * 60 + ss;
}

enum class GuardResult { kOk, kZeroDuration, kAlreadyEnded };

// Reject zero-length and already-ended programs. A program currently
// on air (started but not ended) is allowed.
inline GuardResult CheckProgram(uint64_t startKey, uint32_t durationSec, uint64_t nowKey) {
    if (durationSec == 0) return GuardResult::kZeroDuration;
    int64_t end = StartKeyToSeconds(startKey) + (int64_t)durationSec;
    if (end <= StartKeyToSeconds(nowKey)) return GuardResult::kAlreadyEnded;
    return GuardResult::kOk;
}

inline SysTime StartKeyToSysTime(uint64_t startKey) {
    SysTime t;
    t.year = (uint16_t)(startKey / 10000000000ULL);
    t.month = (uint16_t)((startKey / 100000000ULL) % 100);
    t.day = (uint16_t)((startKey / 1000000ULL) % 100);
    t.hour = (uint16_t)((startKey / 10000ULL) % 100);
    t.minute = (uint16_t)((startKey / 100ULL) % 100);
    t.second = (uint16_t)(startKey % 100ULL);
    return t;
}

} // namespace edcbcore
