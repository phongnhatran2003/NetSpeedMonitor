#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <evntrace.h>
#include <evntcons.h>
#include <tlhelp32.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "appmon.h"

#define APPMON_SESSION_NAME L"NetSpeedMonitor_AppNetTrace"
#define MAX_PID_SLOTS       512

// Microsoft-Windows-Kernel-Network {7DD42A49-5329-4832-8DFD-43D979153A88}
static const GUID KERNEL_NETWORK_GUID = {
    0x7DD42A49, 0x5329, 0x4832,
    { 0x8D, 0xFD, 0x43, 0xD9, 0x79, 0x15, 0x3A, 0x88 }
};

typedef struct {
    EVENT_TRACE_PROPERTIES props;
    WCHAR sessionName[64];
} TracePropsBuf;

typedef struct {
    DWORD     pid;
    ULONG64   inBytes;
    ULONG64   outBytes;
    WCHAR     name[64];
    BOOL      nameResolved;
    int       idleTicks;
} PidSlot;

typedef struct {
    DWORD   pid;
    ULONG64 inBytes;
    ULONG64 outBytes;
    WCHAR   name[64];
    BOOL    nameResolved;
} SampleItem;

static CRITICAL_SECTION g_cs;
static BOOL             g_csInit = FALSE;
static PidSlot          g_slots[MAX_PID_SLOTS];
static int              g_slotCount = 0;

static AppMonStatus     g_status = APPMON_NEED_ADMIN;
static TRACEHANDLE      g_sessionHandle = 0;
static TRACEHANDLE      g_traceHandle = (TRACEHANDLE)INVALID_HANDLE_VALUE;
static HANDLE           g_hThread = NULL;
static volatile LONG    g_stopping = 0;

BOOL AppMon_IsElevated(void) {
    HANDLE hToken = NULL;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken)) {
        return FALSE;
    }
    TOKEN_ELEVATION elev = {0};
    DWORD size = sizeof(elev);
    BOOL ok = GetTokenInformation(hToken, TokenElevation, &elev, size, &size);
    CloseHandle(hToken);
    return ok && (elev.TokenIsElevated != 0);
}

static BOOL IsIPv6Loopback(const BYTE *addr) {
    for (int i = 0; i < 15; i++) {
        if (addr[i] != 0) return FALSE;
    }
    return addr[15] == 1;
}

static BOOL GuidEquals(const GUID *a, const GUID *b) {
    return memcmp(a, b, sizeof(GUID)) == 0;
}

static VOID WINAPI EtwEventCallback(PEVENT_RECORD ev) {
    if (InterlockedCompareExchange(&g_stopping, 0, 0) != 0) return;
    if (!ev || !ev->UserData || ev->UserDataLength < 8) return;
    if (!GuidEquals(&ev->EventHeader.ProviderId, &KERNEL_NETWORK_GUID)) return;

    USHORT id = ev->EventHeader.EventDescriptor.Id;
    BOOL isSend = FALSE;
    BOOL isIPv6 = FALSE;

    switch (id) {
        case 10: case 42: isSend = TRUE;  isIPv6 = FALSE; break; // TCPv4 / UDPv4 Send
        case 11: case 43: isSend = FALSE; isIPv6 = FALSE; break; // TCPv4 / UDPv4 Recv
        case 26: case 58: isSend = TRUE;  isIPv6 = TRUE;  break; // TCPv6 / UDPv6 Send
        case 27: case 59: isSend = FALSE; isIPv6 = TRUE;  break; // TCPv6 / UDPv6 Recv
        default: return;
    }

    const BYTE *raw = (const BYTE *)ev->UserData;

    // Bỏ qua lưu lượng nội bộ loopback (127.x.x.x hoặc ::1)
    if (!isIPv6 && ev->UserDataLength >= 16) {
        if (raw[8] == 127 && raw[12] == 127) return;
    } else if (isIPv6 && ev->UserDataLength >= 40) {
        if (IsIPv6Loopback(raw + 8) && IsIPv6Loopback(raw + 24)) return;
    }

    UINT32 pid = 0;
    UINT32 bytes = 0;
    memcpy(&pid, raw, sizeof(UINT32));
    if (pid == 0xFFFFFFFF && ev->EventHeader.ProcessId != 0xFFFFFFFF) {
        pid = ev->EventHeader.ProcessId;
    }
    memcpy(&bytes, raw + 4, sizeof(UINT32));
    if (bytes == 0) return;

    EnterCriticalSection(&g_cs);
    int found = -1;
    for (int i = 0; i < g_slotCount; i++) {
        if (g_slots[i].pid == pid) {
            found = i;
            break;
        }
    }
    if (found < 0 && g_slotCount < MAX_PID_SLOTS) {
        found = g_slotCount++;
        memset(&g_slots[found], 0, sizeof(PidSlot));
        g_slots[found].pid = pid;
    }
    if (found >= 0) {
        if (isSend) g_slots[found].outBytes += (ULONG64)bytes;
        else        g_slots[found].inBytes  += (ULONG64)bytes;
        g_slots[found].idleTicks = 0;
    }
    LeaveCriticalSection(&g_cs);
}

static DWORD WINAPI EtwConsumerThread(LPVOID param) {
    (void)param;
    TRACEHANDLE h = g_traceHandle;
    if (h != (TRACEHANDLE)INVALID_HANDLE_VALUE && h != 0) {
        ProcessTrace(&h, 1, NULL, NULL);
        CloseTrace(h);
    }
    g_traceHandle = (TRACEHANDLE)INVALID_HANDLE_VALUE;
    return 0;
}

static void InitPropsBuf(TracePropsBuf *buf) {
    memset(buf, 0, sizeof(*buf));
    buf->props.Wnode.BufferSize    = sizeof(*buf);
    buf->props.Wnode.Flags         = WNODE_FLAG_TRACED_GUID;
    buf->props.Wnode.ClientContext = 1; // QPC
    buf->props.LogFileMode         = EVENT_TRACE_REAL_TIME_MODE;
    buf->props.BufferSize          = 64;
    buf->props.MinimumBuffers      = 4;
    buf->props.MaximumBuffers      = 16;
    buf->props.FlushTimer          = 1; // Xả buffer mỗi 1 giây để hiển thị tức thì
    buf->props.LoggerNameOffset    = (ULONG)offsetof(TracePropsBuf, sessionName);
    wcsncpy(buf->sessionName, APPMON_SESSION_NAME, 63);
    buf->sessionName[63] = L'\0';
}

AppMonStatus AppMon_Start(void) {
    InterlockedExchange(&g_stopping, 0);

    if (!g_csInit) {
        InitializeCriticalSection(&g_cs);
        g_csInit = TRUE;
    }

    if (!AppMon_IsElevated()) {
        g_status = APPMON_NEED_ADMIN;
        return g_status;
    }

    // Dọn sạch phiên ETW cũ nếu lần chạy trước bị đóng đột ngột (taskkill)
    TracePropsBuf stopBuf;
    InitPropsBuf(&stopBuf);
    ControlTraceW(0, APPMON_SESSION_NAME, &stopBuf.props, EVENT_TRACE_CONTROL_STOP);

    TracePropsBuf startBuf;
    InitPropsBuf(&startBuf);
    ULONG err = StartTraceW(&g_sessionHandle, APPMON_SESSION_NAME, &startBuf.props);
    if (err != ERROR_SUCCESS) {
        g_status = (err == ERROR_ACCESS_DENIED) ? APPMON_NEED_ADMIN : APPMON_ERROR;
        return g_status;
    }

    // Keyword 0x10 (IPv4) | 0x20 (IPv6) = 0x30
    err = EnableTraceEx2(
        g_sessionHandle,
        &KERNEL_NETWORK_GUID,
        EVENT_CONTROL_CODE_ENABLE_PROVIDER,
        TRACE_LEVEL_INFORMATION,
        0x30ULL,
        0ULL,
        0,
        NULL
    );
    if (err != ERROR_SUCCESS) {
        ControlTraceW(g_sessionHandle, APPMON_SESSION_NAME, &stopBuf.props, EVENT_TRACE_CONTROL_STOP);
        g_sessionHandle = 0;
        g_status = APPMON_ERROR;
        return g_status;
    }

    EVENT_TRACE_LOGFILEW logfile;
    memset(&logfile, 0, sizeof(logfile));
    logfile.LoggerName          = (LPWSTR)APPMON_SESSION_NAME;
    logfile.ProcessTraceMode    = PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD;
    logfile.EventRecordCallback = EtwEventCallback;

    g_traceHandle = OpenTraceW(&logfile);
    if (g_traceHandle == (TRACEHANDLE)INVALID_HANDLE_VALUE || g_traceHandle == 0) {
        ControlTraceW(g_sessionHandle, APPMON_SESSION_NAME, &stopBuf.props, EVENT_TRACE_CONTROL_STOP);
        g_sessionHandle = 0;
        g_status = APPMON_ERROR;
        return g_status;
    }

    g_hThread = CreateThread(NULL, 0, EtwConsumerThread, NULL, 0, NULL);
    if (!g_hThread) {
        CloseTrace(g_traceHandle);
        g_traceHandle = (TRACEHANDLE)INVALID_HANDLE_VALUE;
        ControlTraceW(g_sessionHandle, APPMON_SESSION_NAME, &stopBuf.props, EVENT_TRACE_CONTROL_STOP);
        g_sessionHandle = 0;
        g_status = APPMON_ERROR;
        return g_status;
    }

    g_status = APPMON_OK;
    return g_status;
}

void AppMon_Stop(void) {
    InterlockedExchange(&g_stopping, 1);

    if (g_sessionHandle != 0) {
        TracePropsBuf stopBuf;
        InitPropsBuf(&stopBuf);
        ControlTraceW(g_sessionHandle, APPMON_SESSION_NAME, &stopBuf.props, EVENT_TRACE_CONTROL_STOP);
        g_sessionHandle = 0;
    }

    BOOL threadExited = TRUE;
    if (g_hThread) {
        threadExited = (WaitForSingleObject(g_hThread, 2500) == WAIT_OBJECT_0);
        CloseHandle(g_hThread);
        g_hThread = NULL;
    }

    if (g_csInit && threadExited) {
        DeleteCriticalSection(&g_cs);
        g_csInit = FALSE;
    }
    g_slotCount = 0;
}

AppMonStatus AppMon_GetStatus(void) {
    return g_status;
}

static BOOL ResolvePidByQuery(DWORD pid, WCHAR *outName, size_t maxLen) {
    if (pid == 0 || pid == 4) {
        wcsncpy(outName, L"System", maxLen - 1);
        outName[maxLen - 1] = L'\0';
        return TRUE;
    }

    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hProc) return FALSE;

    WCHAR fullPath[MAX_PATH];
    DWORD pathLen = MAX_PATH;
    BOOL ok = QueryFullProcessImageNameW(hProc, 0, fullPath, &pathLen);
    CloseHandle(hProc);
    if (!ok) return FALSE;

    const WCHAR *slash = wcsrchr(fullPath, L'\\');
    const WCHAR *base  = slash ? (slash + 1) : fullPath;
    wcsncpy(outName, base, maxLen - 1);
    outName[maxLen - 1] = L'\0';
    return TRUE;
}

static void ResolveMissingFromSnapshot(SampleItem *items, int count) {
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE) return;

    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(hSnap, &pe)) {
        do {
            for (int i = 0; i < count; i++) {
                if (!items[i].nameResolved && items[i].pid == pe.th32ProcessID) {
                    wcsncpy(items[i].name, pe.szExeFile, 63);
                    items[i].name[63] = L'\0';
                    items[i].nameResolved = TRUE;
                }
            }
        } while (Process32NextW(hSnap, &pe));
    }
    CloseHandle(hSnap);
}

static int CompareAppUsageDesc(const void *a, const void *b) {
    const AppNetUsage *ua = (const AppNetUsage *)a;
    const AppNetUsage *ub = (const AppNetUsage *)b;
    double ta = ua->downBps + ua->upBps;
    double tb = ub->downBps + ub->upBps;
    if (tb > ta) return 1;
    if (tb < ta) return -1;
    return _wcsicmp(ua->name, ub->name);
}

int AppMon_Sample(double dtSec, AppNetUsage *outList, int maxItems) {
    if (g_status != APPMON_OK || !g_csInit || dtSec <= 0.05 || !outList || maxItems <= 0) {
        return 0;
    }

    SampleItem snap[MAX_PID_SLOTS];
    int snapCount = 0;

    // Bước 1: Rút bộ đếm byte và dọn các tiến trình đã im lặng lâu
    EnterCriticalSection(&g_cs);
    int writeIdx = 0;
    for (int i = 0; i < g_slotCount; i++) {
        PidSlot *s = &g_slots[i];
        if (s->inBytes > 0 || s->outBytes > 0) {
            if (snapCount < MAX_PID_SLOTS) {
                snap[snapCount].pid          = s->pid;
                snap[snapCount].inBytes      = s->inBytes;
                snap[snapCount].outBytes     = s->outBytes;
                snap[snapCount].nameResolved = s->nameResolved;
                if (s->nameResolved) {
                    wcsncpy(snap[snapCount].name, s->name, 63);
                    snap[snapCount].name[63] = L'\0';
                } else {
                    snap[snapCount].name[0] = L'\0';
                }
                snapCount++;
            }
            s->inBytes  = 0;
            s->outBytes = 0;
            s->idleTicks = 0;
            g_slots[writeIdx++] = *s;
        } else {
            s->idleTicks++;
            if (s->idleTicks <= 15) {
                g_slots[writeIdx++] = *s;
            }
        }
    }
    g_slotCount = writeIdx;
    LeaveCriticalSection(&g_cs);

    if (snapCount == 0) return 0;

    // Bước 2: Tra tên file .exe ngoài vùng khóa (tránh chặn luồng ETW)
    BOOL needFallback = FALSE;
    for (int i = 0; i < snapCount; i++) {
        if (!snap[i].nameResolved) {
            if (ResolvePidByQuery(snap[i].pid, snap[i].name, 64)) {
                snap[i].nameResolved = TRUE;
            } else {
                needFallback = TRUE;
            }
        }
    }
    if (needFallback) {
        ResolveMissingFromSnapshot(snap, snapCount);
    }

    // Cập nhật cache tên tiến trình ngược lại vào g_slots
    EnterCriticalSection(&g_cs);
    for (int i = 0; i < snapCount; i++) {
        if (!snap[i].nameResolved) continue;
        for (int j = 0; j < g_slotCount; j++) {
            if (g_slots[j].pid == snap[i].pid && !g_slots[j].nameResolved) {
                wcsncpy(g_slots[j].name, snap[i].name, 63);
                g_slots[j].name[63] = L'\0';
                g_slots[j].nameResolved = TRUE;
                break;
            }
        }
    }
    LeaveCriticalSection(&g_cs);

    // Bước 3: Gộp các tiến trình cùng tên .exe (ví dụ nhiều tab chrome.exe)
    AppNetUsage grouped[MAX_PID_SLOTS];
    int groupCount = 0;

    for (int i = 0; i < snapCount; i++) {
        WCHAR appName[64];
        if (snap[i].nameResolved && snap[i].name[0] != L'\0') {
            wcsncpy(appName, snap[i].name, 63);
            appName[63] = L'\0';
        } else {
            _snwprintf(appName, 63, L"PID %lu", (unsigned long)snap[i].pid);
            appName[63] = L'\0';
        }

        double dBps = (double)snap[i].inBytes  / dtSec;
        double uBps = (double)snap[i].outBytes / dtSec;
        if (dBps + uBps < 1.0) continue;

        int existing = -1;
        for (int k = 0; k < groupCount; k++) {
            if (_wcsicmp(grouped[k].name, appName) == 0) {
                existing = k;
                break;
            }
        }
        if (existing >= 0) {
            grouped[existing].downBps += dBps;
            grouped[existing].upBps   += uBps;
        } else if (groupCount < MAX_PID_SLOTS) {
            wcsncpy(grouped[groupCount].name, appName, 63);
            grouped[groupCount].name[63] = L'\0';
            grouped[groupCount].downBps  = dBps;
            grouped[groupCount].upBps    = uBps;
            groupCount++;
        }
    }

    if (groupCount == 0) return 0;

    qsort(grouped, (size_t)groupCount, sizeof(AppNetUsage), CompareAppUsageDesc);

    int outCount = (groupCount < maxItems) ? groupCount : maxItems;
    for (int i = 0; i < outCount; i++) {
        outList[i] = grouped[i];
    }
    return outCount;
}