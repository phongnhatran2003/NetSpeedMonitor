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
#include <winhttp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lang.h"
#include "speedtest.h"

#define IDI_APP_ICON        101
#define WM_ST_UPDATE        (WM_USER + 10)
#define WM_ST_FINISHED      (WM_USER + 11)

#define ID_BTN_ACTION       2001
#define ID_BTN_CLOSE        2002

#define ST_WIN_W            380
#define ST_WIN_H            305

#define ST_NUM_THREADS      4
#define ST_PHASE_MS         6000
#define ST_WARMUP_MS        800
#define ST_UPLOAD_REQ_SIZE  (2 * 1024 * 1024)
#define ST_UPLOAD_CHUNK     32768
#define ST_DOWNLOAD_CHUNK   65536

#define ST_HOST             L"speed.cloudflare.com"
#define ST_USER_AGENT       L"NetSpeedMonitor/1.0"

typedef enum {
    PHASE_IDLE = 0,
    PHASE_PING,
    PHASE_DOWNLOAD,
    PHASE_UPLOAD,
    PHASE_DONE,
    PHASE_CANCELLED,
    PHASE_ERROR
} TestPhase;

typedef enum {
    ST_MSG_PREPARE = 0,
    ST_MSG_CONNECTING,
    ST_MSG_PINGING,
    ST_MSG_DOWNLOADING,
    ST_MSG_UPLOADING,
    ST_MSG_DONE,
    ST_MSG_CANCELLING,
    ST_MSG_CANCELLED,
    ST_MSG_ERR_INIT,
    ST_MSG_ERR_CONN,
    ST_MSG_ERR_DOWN,
    ST_MSG_ERR_UP,
    ST_MSG_ERR_THREAD
} StatusMsgId;

typedef struct {
    TestPhase   phase;
    StatusMsgId msgId;
    double      pingMs;
    double      jitterMs;
    double      downMbps;
    double      upMbps;
    BOOL        hasPing;
    BOOL        hasDown;
    BOOL        hasUp;
    int         progress;
} SpeedtestUIState;

static CRITICAL_SECTION g_cs;
static BOOL             g_csInit = FALSE;
static SpeedtestUIState g_ui = {0};

static HWND             g_hWnd = NULL;
static HWND             g_hBtnAction = NULL;
static HWND             g_hBtnClose = NULL;
static HINSTANCE        g_hInst = NULL;
static BOOL             g_classRegistered = FALSE;

static HANDLE           g_hManagerThread = NULL;
static volatile LONG    g_isRunning = 0;
static volatile LONG    g_cancelReq = 0;
static volatile LONG    g_phaseStop = 0;
static ULONGLONG        g_phaseBytes = 0;

static BYTE             g_uploadBuf[ST_UPLOAD_CHUNK];
static BOOL             g_uploadBufReady = FALSE;

static HFONT g_fontTitle = NULL;
static HFONT g_fontSub   = NULL;
static HFONT g_fontLabel = NULL;
static HFONT g_fontBig   = NULL;
static HFONT g_fontMed   = NULL;
static HFONT g_fontBtn   = NULL;

static const WCHAR *GetStatusText(StatusMsgId id) {
    switch (id) {
        case ST_MSG_PREPARE:     return Tr(L"Preparing speedtest...", L"Đang chuẩn bị kiểm tra...");
        case ST_MSG_CONNECTING:  return Tr(L"Connecting to Cloudflare server...", L"Đang kết nối máy chủ Cloudflare...");
        case ST_MSG_PINGING:     return Tr(L"Measuring latency (Ping & Jitter)...", L"Đang đo độ trễ (Ping & Jitter)...");
        case ST_MSG_DOWNLOADING: return Tr(L"Testing download speed...", L"Đang đo tốc độ tải xuống (Download)...");
        case ST_MSG_UPLOADING:   return Tr(L"Testing upload speed...", L"Đang đo tốc độ tải lên (Upload)...");
        case ST_MSG_DONE:        return Tr(L"Internet speedtest completed.", L"Hoàn tất kiểm tra tốc độ Internet.");
        case ST_MSG_CANCELLING:  return Tr(L"Cancelling...", L"Đang hủy...");
        case ST_MSG_CANCELLED:   return Tr(L"Speedtest cancelled.", L"Đã hủy đo tốc độ.");
        case ST_MSG_ERR_INIT:    return Tr(L"Failed to initialize WinHTTP session.", L"Không thể khởi tạo kết nối WinHTTP.");
        case ST_MSG_ERR_CONN:    return Tr(L"Network or server connection error.", L"Lỗi kết nối mạng hoặc máy chủ.");
        case ST_MSG_ERR_DOWN:    return Tr(L"Failed to measure download speed.", L"Không thể đo tốc độ tải xuống.");
        case ST_MSG_ERR_UP:      return Tr(L"Failed to measure upload speed.", L"Không thể đo tốc độ tải lên.");
        case ST_MSG_ERR_THREAD:  return Tr(L"Failed to start speedtest thread.", L"Không thể tạo luồng đo tốc độ.");
        default:                 return L"";
    }
}

static double AbsDouble(double v) { return (v < 0.0) ? -v : v; }
static BOOL IsCancelled(void) { return InterlockedCompareExchange(&g_cancelReq, 0, 0) != 0; }
static BOOL ShouldStopPhase(void) { return IsCancelled() || (InterlockedCompareExchange(&g_phaseStop, 0, 0) != 0); }

static void AddPhaseBytes(DWORD n) {
    EnterCriticalSection(&g_cs);
    g_phaseBytes += (ULONGLONG)n;
    LeaveCriticalSection(&g_cs);
}

static ULONGLONG GetPhaseBytes(void) {
    EnterCriticalSection(&g_cs);
    ULONGLONG val = g_phaseBytes;
    LeaveCriticalSection(&g_cs);
    return val;
}

static void ResetPhaseBytes(void) {
    EnterCriticalSection(&g_cs);
    g_phaseBytes = 0;
    LeaveCriticalSection(&g_cs);
}

static void NotifyUI(void) {
    if (g_hWnd && IsWindow(g_hWnd)) {
        PostMessageW(g_hWnd, WM_ST_UPDATE, 0, 0);
    }
}

static void SetStatus(TestPhase phase, int progress, StatusMsgId msgId) {
    EnterCriticalSection(&g_cs);
    g_ui.phase = phase;
    if (progress >= 0) g_ui.progress = progress;
    g_ui.msgId = msgId;
    LeaveCriticalSection(&g_cs);
    NotifyUI();
}

static void UpdateButtonsText(void) {
    if (g_hWnd && IsWindow(g_hWnd)) {
        SetWindowTextW(g_hWnd, Tr(L"NetSpeed Monitor - Speedtest", L"NetSpeed Monitor - Đo tốc độ"));
    }
    if (g_hBtnClose) {
        SetWindowTextW(g_hBtnClose, Tr(L"Close", L"Đóng"));
    }
    if (g_hBtnAction) {
        if (InterlockedCompareExchange(&g_isRunning, 0, 0) != 0) {
            if (IsCancelled()) {
                SetWindowTextW(g_hBtnAction, Tr(L"Cancelling...", L"Đang hủy..."));
            } else {
                SetWindowTextW(g_hBtnAction, Tr(L"Cancel", L"Hủy"));
            }
        } else {
            SetWindowTextW(g_hBtnAction, Tr(L"Test Again", L"Đo lại"));
        }
    }
}

static HINTERNET OpenHttpSession(void) {
    HINTERNET hSession = WinHttpOpen(
        ST_USER_AGENT,
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0
    );
    if (hSession) {
        WinHttpSetTimeouts(hSession, 4000, 4000, 4000, 4000);
    }
    return hSession;
}

static BOOL RunPingPhase(HINTERNET hSession) {
    SetStatus(PHASE_PING, 3, ST_MSG_CONNECTING);

    HINTERNET hConnect = WinHttpConnect(hSession, ST_HOST, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) return FALSE;

    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);

    BYTE drainBuf[256];
    double samples[6];
    int validCount = 0;

    for (int i = 0; i < 7 && !IsCancelled(); i++) {
        HINTERNET hReq = WinHttpOpenRequest(
            hConnect, L"GET", L"/__down?bytes=0",
            NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
            WINHTTP_FLAG_SECURE | WINHTTP_FLAG_REFRESH
        );
        if (!hReq) {
            if (i == 0) { WinHttpCloseHandle(hConnect); return FALSE; }
            continue;
        }

        LARGE_INTEGER t1, t2;
        QueryPerformanceCounter(&t1);
        BOOL ok = WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                     WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
               && WinHttpReceiveResponse(hReq, NULL);
        QueryPerformanceCounter(&t2);

        if (ok) {
            DWORD dwRead = 0;
            while (WinHttpReadData(hReq, drainBuf, sizeof(drainBuf), &dwRead) && dwRead > 0) {}
        }
        WinHttpCloseHandle(hReq);

        if (!ok) {
            if (i == 0) { WinHttpCloseHandle(hConnect); return FALSE; }
            continue;
        }

        if (i == 0) {
            SetStatus(PHASE_PING, 6, ST_MSG_PINGING);
            continue;
        }

        double ms = (double)(t2.QuadPart - t1.QuadPart) * 1000.0 / (double)freq.QuadPart;
        samples[validCount++] = ms;

        double minPing = samples[0];
        for (int k = 1; k < validCount; k++) {
            if (samples[k] < minPing) minPing = samples[k];
        }

        double jitter = 0.0;
        if (validCount > 1) {
            double diffSum = 0.0;
            for (int k = 1; k < validCount; k++) {
                diffSum += AbsDouble(samples[k] - samples[k - 1]);
            }
            jitter = diffSum / (double)(validCount - 1);
        }

        EnterCriticalSection(&g_cs);
        g_ui.pingMs   = minPing;
        g_ui.jitterMs = jitter;
        g_ui.hasPing  = TRUE;
        g_ui.progress = 6 + (validCount * 10) / 6;
        LeaveCriticalSection(&g_cs);
        NotifyUI();
    }

    WinHttpCloseHandle(hConnect);
    return (validCount > 0);
}

static DWORD WINAPI DownloadWorkerProc(LPVOID param) {
    HINTERNET hSession = (HINTERNET)param;
    HINTERNET hConnect = WinHttpConnect(hSession, ST_HOST, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) return 0;

    BYTE *buf = (BYTE *)malloc(ST_DOWNLOAD_CHUNK);
    if (!buf) {
        WinHttpCloseHandle(hConnect);
        return 0;
    }

    while (!ShouldStopPhase()) {
        HINTERNET hReq = WinHttpOpenRequest(
            hConnect, L"GET", L"/__down?bytes=25000000",
            NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
            WINHTTP_FLAG_SECURE | WINHTTP_FLAG_REFRESH
        );
        if (!hReq) break;

        BOOL ok = WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                     WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
               && WinHttpReceiveResponse(hReq, NULL);
        if (ok) {
            DWORD dwRead = 0;
            while (!ShouldStopPhase()) {
                if (!WinHttpReadData(hReq, buf, ST_DOWNLOAD_CHUNK, &dwRead) || dwRead == 0) {
                    break;
                }
                AddPhaseBytes(dwRead);
            }
        }
        WinHttpCloseHandle(hReq);
        if (!ok) Sleep(100);
    }

    free(buf);
    WinHttpCloseHandle(hConnect);
    return 0;
}

static DWORD WINAPI UploadWorkerProc(LPVOID param) {
    HINTERNET hSession = (HINTERNET)param;
    HINTERNET hConnect = WinHttpConnect(hSession, ST_HOST, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) return 0;

    const WCHAR *headers = L"Content-Type: application/octet-stream\r\n";
    BYTE drainBuf[256];

    while (!ShouldStopPhase()) {
        HINTERNET hReq = WinHttpOpenRequest(
            hConnect, L"POST", L"/__up",
            NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
            WINHTTP_FLAG_SECURE | WINHTTP_FLAG_REFRESH
        );
        if (!hReq) break;

        BOOL ok = WinHttpSendRequest(
            hReq, headers, (DWORD)-1L,
            WINHTTP_NO_REQUEST_DATA, 0,
            ST_UPLOAD_REQ_SIZE, 0
        );

        if (ok) {
            DWORD remaining = ST_UPLOAD_REQ_SIZE;
            BOOL completed = TRUE;
            while (remaining > 0 && !ShouldStopPhase()) {
                DWORD toWrite = (remaining > ST_UPLOAD_CHUNK) ? ST_UPLOAD_CHUNK : remaining;
                DWORD written = 0;
                if (!WinHttpWriteData(hReq, g_uploadBuf, toWrite, &written) || written == 0) {
                    completed = FALSE;
                    break;
                }
                AddPhaseBytes(written);
                remaining -= written;
            }
            if (completed && !ShouldStopPhase()) {
                if (WinHttpReceiveResponse(hReq, NULL)) {
                    DWORD dwRead = 0;
                    while (WinHttpReadData(hReq, drainBuf, sizeof(drainBuf), &dwRead) && dwRead > 0) {}
                }
            }
        }

        WinHttpCloseHandle(hReq);
        if (!ok) Sleep(100);
    }

    WinHttpCloseHandle(hConnect);
    return 0;
}

static BOOL RunTransferPhase(HINTERNET hSession, BOOL isUpload) {
    ResetPhaseBytes();
    InterlockedExchange(&g_phaseStop, 0);

    int startPct = isUpload ? 58 : 16;
    int spanPct  = 42;
    SetStatus(
        isUpload ? PHASE_UPLOAD : PHASE_DOWNLOAD,
        startPct,
        isUpload ? ST_MSG_UPLOADING : ST_MSG_DOWNLOADING
    );

    HANDLE hThreads[ST_NUM_THREADS] = {0};
    int started = 0;
    for (int i = 0; i < ST_NUM_THREADS; i++) {
        hThreads[i] = CreateThread(
            NULL, 0,
            isUpload ? UploadWorkerProc : DownloadWorkerProc,
            hSession, 0, NULL
        );
        if (hThreads[i]) started++;
    }
    if (started == 0) return FALSE;

    ULONGLONG tStart = GetTickCount64();
    BOOL      warmupDone = FALSE;
    ULONGLONG warmupBytes = 0;
    ULONGLONG warmupTick  = 0;

    while (!IsCancelled()) {
        Sleep(100);
        ULONGLONG now = GetTickCount64();
        ULONGLONG elapsed = now - tStart;
        ULONGLONG curBytes = GetPhaseBytes();

        if (!warmupDone && elapsed >= ST_WARMUP_MS) {
            warmupDone  = TRUE;
            warmupBytes = curBytes;
            warmupTick  = now;
        }

        double mbps = 0.0;
        if (warmupDone && (now - warmupTick) >= 200) {
            double dt = (double)(now - warmupTick) / 1000.0;
            mbps = ((double)(curBytes - warmupBytes) * 8.0) / (dt * 1000000.0);
        } else if (elapsed >= 200) {
            double dt = (double)elapsed / 1000.0;
            mbps = ((double)curBytes * 8.0) / (dt * 1000000.0);
        }

        int pct = startPct + (int)((elapsed * (ULONGLONG)spanPct) / ST_PHASE_MS);
        if (pct > startPct + spanPct) pct = startPct + spanPct;

        EnterCriticalSection(&g_cs);
        if (isUpload) {
            g_ui.upMbps = mbps;
            g_ui.hasUp  = TRUE;
        } else {
            g_ui.downMbps = mbps;
            g_ui.hasDown  = TRUE;
        }
        g_ui.progress = pct;
        LeaveCriticalSection(&g_cs);
        NotifyUI();

        if (elapsed >= ST_PHASE_MS) break;
    }

    InterlockedExchange(&g_phaseStop, 1);
    for (int i = 0; i < ST_NUM_THREADS; i++) {
        if (hThreads[i]) {
            WaitForSingleObject(hThreads[i], INFINITE);
            CloseHandle(hThreads[i]);
        }
    }

    return !IsCancelled() && (GetPhaseBytes() > 0);
}

static DWORD WINAPI SpeedtestManagerProc(LPVOID param) {
    (void)param;

    if (!g_uploadBufReady) {
        for (int i = 0; i < ST_UPLOAD_CHUNK; i++) {
            g_uploadBuf[i] = (BYTE)((i * 131 + 17) & 0xFF);
        }
        g_uploadBufReady = TRUE;
    }

    HINTERNET hSession = OpenHttpSession();
    if (!hSession) {
        SetStatus(PHASE_ERROR, 0, ST_MSG_ERR_INIT);
        goto done;
    }

    if (!RunPingPhase(hSession)) {
        SetStatus(IsCancelled() ? PHASE_CANCELLED : PHASE_ERROR, 0,
                  IsCancelled() ? ST_MSG_CANCELLED : ST_MSG_ERR_CONN);
        WinHttpCloseHandle(hSession);
        goto done;
    }

    if (!IsCancelled() && !RunTransferPhase(hSession, FALSE)) {
        SetStatus(IsCancelled() ? PHASE_CANCELLED : PHASE_ERROR, 0,
                  IsCancelled() ? ST_MSG_CANCELLED : ST_MSG_ERR_DOWN);
        WinHttpCloseHandle(hSession);
        goto done;
    }

    if (!IsCancelled() && !RunTransferPhase(hSession, TRUE)) {
        SetStatus(IsCancelled() ? PHASE_CANCELLED : PHASE_ERROR, 0,
                  IsCancelled() ? ST_MSG_CANCELLED : ST_MSG_ERR_UP);
        WinHttpCloseHandle(hSession);
        goto done;
    }

    WinHttpCloseHandle(hSession);

    if (IsCancelled()) {
        SetStatus(PHASE_CANCELLED, 0, ST_MSG_CANCELLED);
    } else {
        SetStatus(PHASE_DONE, 100, ST_MSG_DONE);
    }

done:
    InterlockedExchange(&g_isRunning, 0);
    if (g_hWnd && IsWindow(g_hWnd)) {
        PostMessageW(g_hWnd, WM_ST_FINISHED, 0, 0);
    }
    return 0;
}

static void StartNewSpeedtest(void) {
    if (InterlockedCompareExchange(&g_isRunning, 1, 0) != 0) return;

    if (g_hManagerThread) {
        CloseHandle(g_hManagerThread);
        g_hManagerThread = NULL;
    }

    InterlockedExchange(&g_cancelReq, 0);
    InterlockedExchange(&g_phaseStop, 0);

    EnterCriticalSection(&g_cs);
    memset(&g_ui, 0, sizeof(g_ui));
    g_ui.phase = PHASE_PING;
    g_ui.msgId = ST_MSG_PREPARE;
    LeaveCriticalSection(&g_cs);

    UpdateButtonsText();
    if (g_hBtnAction) EnableWindow(g_hBtnAction, TRUE);
    InvalidateRect(g_hWnd, NULL, FALSE);

    g_hManagerThread = CreateThread(NULL, 0, SpeedtestManagerProc, NULL, 0, NULL);
    if (!g_hManagerThread) {
        InterlockedExchange(&g_isRunning, 0);
        SetStatus(PHASE_ERROR, 0, ST_MSG_ERR_THREAD);
        UpdateButtonsText();
    }
}

static void RequestCancelSpeedtest(void) {
    if (InterlockedCompareExchange(&g_isRunning, 0, 0) == 0) return;
    InterlockedExchange(&g_cancelReq, 1);
    InterlockedExchange(&g_phaseStop, 1);
    SetStatus(PHASE_CANCELLED, -1, ST_MSG_CANCELLING);
    UpdateButtonsText();
    if (g_hBtnAction) EnableWindow(g_hBtnAction, FALSE);
}

static void DrawMetricCard(
    HDC hdc, RECT rc,
    const WCHAR *label, COLORREF labelColor,
    const WCHAR *value, HFONT valFont,
    const WCHAR *subText
) {
    HBRUSH hBrush = CreateSolidBrush(RGB(255, 255, 255));
    HPEN   hPen   = CreatePen(PS_SOLID, 1, RGB(226, 232, 240));
    HGDIOBJ oldB  = SelectObject(hdc, hBrush);
    HGDIOBJ oldP  = SelectObject(hdc, hPen);

    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, 10, 10);

    SelectObject(hdc, oldB);
    SelectObject(hdc, oldP);
    DeleteObject(hBrush);
    DeleteObject(hPen);

    RECT rLbl = { rc.left + 12, rc.top + 8, rc.right - 12, rc.top + 26 };
    SelectObject(hdc, g_fontLabel);
    SetTextColor(hdc, labelColor);
    DrawTextW(hdc, label, -1, &rLbl, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    RECT rVal = { rc.left + 12, rc.top + 27, rc.right - 12, rc.top + 60 };
    SelectObject(hdc, valFont);
    SetTextColor(hdc, RGB(15, 23, 42));
    DrawTextW(hdc, value, -1, &rVal, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    if (subText && subText[0] != L'\0') {
        RECT rSub = { rc.left + 12, rc.top + 60, rc.right - 12, rc.bottom - 8 };
        SelectObject(hdc, g_fontSub);
        SetTextColor(hdc, RGB(100, 116, 139));
        DrawTextW(hdc, subText, -1, &rSub, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    }
}

static void PaintSpeedtestWindow(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);

    RECT client;
    GetClientRect(hwnd, &client);
    int w = client.right - client.left;
    int h = client.bottom - client.top;

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ oldBmp = SelectObject(memDC, memBmp);

    HBRUSH bgBrush = CreateSolidBrush(RGB(248, 250, 252));
    FillRect(memDC, &client, bgBrush);
    DeleteObject(bgBrush);
    SetBkMode(memDC, TRANSPARENT);

    SpeedtestUIState st;
    EnterCriticalSection(&g_cs);
    st = g_ui;
    LeaveCriticalSection(&g_cs);

    RECT rTitle = { 18, 12, 265, 36 };
    SelectObject(memDC, g_fontTitle);
    SetTextColor(memDC, RGB(15, 23, 42));
    DrawTextW(memDC, Tr(L"Internet Speedtest", L"Kiểm tra tốc độ Internet"),
              -1, &rTitle, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    RECT rSrv = { 265, 14, w - 18, 36 };
    SelectObject(memDC, g_fontSub);
    SetTextColor(memDC, RGB(100, 116, 139));
    DrawTextW(memDC, L"Cloudflare", -1, &rSrv, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);

    RECT rStatus = { 18, 38, w - 18, 58 };
    SelectObject(memDC, g_fontSub);
    if (st.phase == PHASE_ERROR) {
        SetTextColor(memDC, RGB(220, 38, 38));
    } else if (st.phase == PHASE_DONE) {
        SetTextColor(memDC, RGB(22, 163, 74));
    } else {
        SetTextColor(memDC, RGB(71, 85, 105));
    }
    DrawTextW(memDC, GetStatusText(st.msgId), -1, &rStatus, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    RECT rTrack = { 18, 63, w - 18, 72 };
    HBRUSH trackBr = CreateSolidBrush(RGB(226, 232, 240));
    HPEN   noPen   = CreatePen(PS_NULL, 0, 0);
    HGDIOBJ oldB   = SelectObject(memDC, trackBr);
    HGDIOBJ oldP   = SelectObject(memDC, noPen);
    RoundRect(memDC, rTrack.left, rTrack.top, rTrack.right, rTrack.bottom, 6, 6);
    SelectObject(memDC, oldB);
    DeleteObject(trackBr);

    if (st.progress > 0) {
        int pct = (st.progress > 100) ? 100 : st.progress;
        int fillW = ((rTrack.right - rTrack.left) * pct) / 100;
        if (fillW < 8) fillW = 8;
        COLORREF barColor = (st.phase == PHASE_DONE) ? RGB(22, 163, 74) : RGB(14, 116, 144);
        HBRUSH fillBr = CreateSolidBrush(barColor);
        oldB = SelectObject(memDC, fillBr);
        RoundRect(memDC, rTrack.left, rTrack.top, rTrack.left + fillW, rTrack.bottom, 6, 6);
        SelectObject(memDC, oldB);
        DeleteObject(fillBr);
    }
    SelectObject(memDC, oldP);
    DeleteObject(noPen);

    WCHAR downStr[32], downSub[32], upStr[32], upSub[32], pingStr[32], jitterStr[32];
    const WCHAR *waitText = Tr(L"Waiting...", L"Chờ đo...");

    if (st.hasDown) {
        _snwprintf(downStr, 31, L"%.1f Mbps", st.downMbps);
        _snwprintf(downSub, 31, L"≈ %.2f MB/s", st.downMbps / 8.0);
    } else {
        _snwprintf(downStr, 31, L"--");
        _snwprintf(downSub, 31, L"%s", waitText);
    }

    if (st.hasUp) {
        _snwprintf(upStr, 31, L"%.1f Mbps", st.upMbps);
        _snwprintf(upSub, 31, L"≈ %.2f MB/s", st.upMbps / 8.0);
    } else {
        _snwprintf(upStr, 31, L"--");
        _snwprintf(upSub, 31, L"%s", waitText);
    }

    if (st.hasPing) {
        _snwprintf(pingStr, 31, L"%.1f ms", st.pingMs);
        _snwprintf(jitterStr, 31, L"%.1f ms", st.jitterMs);
    } else {
        _snwprintf(pingStr, 31, L"--");
        _snwprintf(jitterStr, 31, L"--");
    }

    RECT rDown   = { 18,  86, 184, 174 };
    RECT rUp     = { 196, 86, 362, 174 };
    RECT rPing   = { 18,  184, 184, 246 };
    RECT rJitter = { 196, 184, 362, 246 };

    DrawMetricCard(memDC, rDown,   L"↓ DOWNLOAD", RGB(14, 116, 144), downStr,   g_fontBig, downSub);
    DrawMetricCard(memDC, rUp,     L"↑ UPLOAD",   RGB(37, 99, 235),  upStr,     g_fontBig, upSub);
    DrawMetricCard(memDC, rPing,   L"PING",       RGB(71, 85, 105),  pingStr,   g_fontMed, NULL);
    DrawMetricCard(memDC, rJitter, L"JITTER",     RGB(71, 85, 105),  jitterStr, g_fontMed, NULL);

    BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);

    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);

    EndPaint(hwnd, &ps);
}

static LRESULT CALLBACK SpeedtestWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            g_fontTitle = CreateFontW(-17, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                      DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
            g_fontSub   = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                      DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
            g_fontLabel = CreateFontW(-11, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                      DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
            g_fontBig   = CreateFontW(-23, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                      DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
            g_fontMed   = CreateFontW(-20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                      DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
            g_fontBtn   = CreateFontW(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                      DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");

            g_hBtnAction = CreateWindowExW(
                0, L"BUTTON", Tr(L"Cancel", L"Hủy"),
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                18, 260, 220, 30,
                hwnd, (HMENU)ID_BTN_ACTION, g_hInst, NULL
            );
            g_hBtnClose = CreateWindowExW(
                0, L"BUTTON", Tr(L"Close", L"Đóng"),
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                248, 260, 114, 30,
                hwnd, (HMENU)ID_BTN_CLOSE, g_hInst, NULL
            );
            SendMessageW(g_hBtnAction, WM_SETFONT, (WPARAM)g_fontBtn, TRUE);
            SendMessageW(g_hBtnClose,  WM_SETFONT, (WPARAM)g_fontBtn, TRUE);
            return 0;

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT:
            PaintSpeedtestWindow(hwnd);
            return 0;

        case WM_ST_UPDATE:
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;

        case WM_ST_FINISHED:
            UpdateButtonsText();
            if (g_hBtnAction) EnableWindow(g_hBtnAction, TRUE);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;

        case WM_COMMAND:
            if (LOWORD(wParam) == ID_BTN_ACTION) {
                if (InterlockedCompareExchange(&g_isRunning, 0, 0) != 0) {
                    RequestCancelSpeedtest();
                } else {
                    StartNewSpeedtest();
                }
                return 0;
            }
            if (LOWORD(wParam) == ID_BTN_CLOSE) {
                SendMessageW(hwnd, WM_CLOSE, 0, 0);
                return 0;
            }
            break;

        case WM_CLOSE:
            RequestCancelSpeedtest();
            ShowWindow(hwnd, SW_HIDE);
            return 0;

        case WM_DESTROY:
            if (g_fontTitle) { DeleteObject(g_fontTitle); g_fontTitle = NULL; }
            if (g_fontSub)   { DeleteObject(g_fontSub);   g_fontSub   = NULL; }
            if (g_fontLabel) { DeleteObject(g_fontLabel); g_fontLabel = NULL; }
            if (g_fontBig)   { DeleteObject(g_fontBig);   g_fontBig   = NULL; }
            if (g_fontMed)   { DeleteObject(g_fontMed);   g_fontMed   = NULL; }
            if (g_fontBtn)   { DeleteObject(g_fontBtn);   g_fontBtn   = NULL; }
            g_hWnd = NULL;
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void Speedtest_Open(HWND hOwner, HINSTANCE hInst) {
    (void)hOwner;
    g_hInst = hInst;

    if (!g_csInit) {
        InitializeCriticalSection(&g_cs);
        g_csInit = TRUE;
    }

    const WCHAR CLASS_NAME[] = L"NetSpeedMonitorSpeedtestWnd";
    if (!g_classRegistered) {
        WNDCLASSEXW wc = {0};
        wc.cbSize        = sizeof(WNDCLASSEXW);
        wc.lpfnWndProc   = SpeedtestWndProc;
        wc.hInstance     = hInst;
        wc.hCursor       = LoadCursorW(NULL, IDC_ARROW);
        wc.hIcon         = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON),
                                             IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR);
        wc.hIconSm       = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON),
                                             IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR);
        wc.lpszClassName = CLASS_NAME;
        if (!RegisterClassExW(&wc)) return;
        g_classRegistered = TRUE;
    }

    if (!g_hWnd) {
        DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
        RECT rc = { 0, 0, ST_WIN_W, ST_WIN_H };
        AdjustWindowRectEx(&rc, style, FALSE, 0);

        int winW = rc.right - rc.left;
        int winH = rc.bottom - rc.top;
        int posX = (GetSystemMetrics(SM_CXSCREEN) - winW) / 2;
        int posY = (GetSystemMetrics(SM_CYSCREEN) - winH) / 2;

        g_hWnd = CreateWindowExW(
            0, CLASS_NAME, Tr(L"NetSpeed Monitor - Speedtest", L"NetSpeed Monitor - Đo tốc độ"),
            style, posX, posY, winW, winH,
            NULL, NULL, hInst, NULL
        );
        if (!g_hWnd) return;
    }

    UpdateButtonsText();
    ShowWindow(g_hWnd, SW_SHOWNORMAL);
    SetForegroundWindow(g_hWnd);

    if (InterlockedCompareExchange(&g_isRunning, 0, 0) == 0) {
        StartNewSpeedtest();
    }
}

void Speedtest_RefreshLanguage(void) {
    if (!g_hWnd || !IsWindow(g_hWnd)) return;
    UpdateButtonsText();
    InvalidateRect(g_hWnd, NULL, FALSE);
}

void Speedtest_Cleanup(void) {
    InterlockedExchange(&g_cancelReq, 1);
    InterlockedExchange(&g_phaseStop, 1);

    if (g_hManagerThread) {
        WaitForSingleObject(g_hManagerThread, 4000);
        CloseHandle(g_hManagerThread);
        g_hManagerThread = NULL;
    }

    if (g_hWnd && IsWindow(g_hWnd)) {
        DestroyWindow(g_hWnd);
        g_hWnd = NULL;
    }

    if (g_csInit) {
        DeleteCriticalSection(&g_cs);
        g_csInit = FALSE;
    }
}