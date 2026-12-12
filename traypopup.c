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
#include <shellapi.h>
#include <stdio.h>
#include <string.h>
#include "lang.h"
#include "traypopup.h"

#define POPUP_W             332
#define TIMER_HOVER_CHECK   201
#define HOVER_HIDE_DELAY_MS 350

static HWND          g_hOwner = NULL;
static HINSTANCE     g_hInst  = NULL;
static UINT          g_trayUid = 1;
static HWND          g_hPopup = NULL;
static BOOL          g_visible = FALSE;

static TrayPopupData g_data = {0};
static RECT          g_trayAnchor = {0};
static ULONGLONG     g_lastHoverTick = 0;

static RECT          g_adminBtnRect = {0};
static BOOL          g_adminBtnVisible = FALSE;
static BOOL          g_adminBtnHover = FALSE;

static HFONT g_fTitle = NULL;
static HFONT g_fLabel = NULL;
static HFONT g_fBig   = NULL;
static HFONT g_fRow   = NULL;
static HFONT g_fSub   = NULL;
static HFONT g_fBtn   = NULL;

static void FormatSpeedPopup(double bytesPerSec, BOOL useBits, WCHAR *outBuf, size_t bufLen) {
    double val = useBits ? (bytesPerSec * 8.0) : bytesPerSec;
    const WCHAR *unitsBytes[] = { L"B/s", L"KB/s", L"MB/s", L"GB/s" };
    const WCHAR *unitsBits[]  = { L"bps", L"Kbps", L"Mbps", L"Gbps" };
    const WCHAR **units = useBits ? unitsBits : unitsBytes;
    double step = useBits ? 1000.0 : 1024.0;

    int idx = 0;
    while (val >= step && idx < 3) {
        val /= step;
        idx++;
    }
    _snwprintf(outBuf, bufLen - 1, L"%.1f %s", val, units[idx]);
    outBuf[bufLen - 1] = L'\0';
}

static int CalcPopupHeight(void) {
    // Tiêu đề + thẻ tốc độ Up/Down thời gian thực
    BOOL dualActive = (g_data.mode == 0 && g_data.hasWifi && g_data.hasLan);
    int topSectionH = dualActive ? 116 : 106;

    // Phần danh sách ứng dụng ngay bên dưới
    int bottomSectionH = 0;
    if (g_data.appStatus == APPMON_OK) {
        int rows = (g_data.appCount > 0) ? g_data.appCount : 1;
        if (rows > 6) rows = 6;
        bottomSectionH = 38 + rows * 25 + 14;
    } else if (g_data.appStatus == APPMON_NEED_ADMIN) {
        bottomSectionH = 92;
    } else {
        bottomSectionH = 62;
    }

    return topSectionH + bottomSectionH;
}

static void PositionAndResizePopup(BOOL showWindow) {
    if (!g_hPopup) return;

    int w = POPUP_W;
    int h = CalcPopupHeight();

    POINT anchorPt;
    NOTIFYICONIDENTIFIER nii;
    memset(&nii, 0, sizeof(nii));
    nii.cbSize = sizeof(nii);
    nii.hWnd   = g_hOwner;
    nii.uID    = g_trayUid;

    RECT iconRc;
    if (SUCCEEDED(Shell_NotifyIconGetRect(&nii, &iconRc)) &&
        (iconRc.right > iconRc.left) && (iconRc.bottom > iconRc.top)) {
        g_trayAnchor = iconRc;
        anchorPt.x = (iconRc.left + iconRc.right) / 2;
        anchorPt.y = iconRc.top;
    } else {
        GetCursorPos(&anchorPt);
        g_trayAnchor.left   = anchorPt.x - 16;
        g_trayAnchor.top    = anchorPt.y - 16;
        g_trayAnchor.right  = anchorPt.x + 16;
        g_trayAnchor.bottom = anchorPt.y + 16;
    }

    HMONITOR hMon = MonitorFromPoint(anchorPt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi;
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(hMon, &mi);
    RECT work = mi.rcWork;

    int x = anchorPt.x - w / 2;
    int y = work.bottom - h - 8;

    // Nếu taskbar nằm phía trên màn hình
    if (anchorPt.y < (work.top + work.bottom) / 2) {
        y = work.top + 8;
    }

    if (x + w > work.right - 8) x = work.right - w - 8;
    if (x < work.left + 8)      x = work.left + 8;
    if (y + h > work.bottom - 8) y = work.bottom - h - 8;
    if (y < work.top + 8)        y = work.top + 8;

    UINT flags = SWP_NOACTIVATE | (showWindow ? SWP_SHOWWINDOW : 0);
    SetWindowPos(g_hPopup, HWND_TOPMOST, x, y, w, h, flags);
}

static void DrawRoundBox(HDC hdc, RECT rc, COLORREF fill, COLORREF border, int radius) {
    HBRUSH hBr  = CreateSolidBrush(fill);
    HPEN   hPen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ oldB = SelectObject(hdc, hBr);
    HGDIOBJ oldP = SelectObject(hdc, hPen);
    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, radius, radius);
    SelectObject(hdc, oldB);
    SelectObject(hdc, oldP);
    DeleteObject(hBr);
    DeleteObject(hPen);
}

static void PaintPopup(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);

    RECT client;
    GetClientRect(hwnd, &client);
    int w = client.right - client.left;
    int h = client.bottom - client.top;

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ oldBmp = SelectObject(memDC, memBmp);

    // Nền và viền ngoài cửa sổ nổi
    HBRUSH bgBr = CreateSolidBrush(RGB(248, 250, 252));
    FillRect(memDC, &client, bgBr);
    DeleteObject(bgBr);

    HPEN framePen = CreatePen(PS_SOLID, 1, RGB(203, 213, 225));
    HGDIOBJ oldP = SelectObject(memDC, framePen);
    HGDIOBJ oldB = SelectObject(memDC, GetStockObject(NULL_BRUSH));
    Rectangle(memDC, 0, 0, w, h);
    SelectObject(memDC, oldB);
    SelectObject(memDC, oldP);
    DeleteObject(framePen);

    SetBkMode(memDC, TRANSPARENT);
    g_adminBtnVisible = FALSE;

    // 1. Thanh tiêu đề trạng thái mạng
    BOOL connected = FALSE;
    const WCHAR *adapterTitle = L"";
    if (g_data.mode == 1) {
        connected = g_data.hasWifi;
        adapterTitle = connected ? L"Wi-Fi" : Tr(L"Wi-Fi (Not connected)", L"Wi-Fi (Chưa kết nối)");
    } else if (g_data.mode == 2) {
        connected = g_data.hasLan;
        adapterTitle = connected ? L"LAN (Ethernet)" : Tr(L"LAN (Disconnected)", L"LAN (Chưa cắm cáp)");
    } else {
        if (g_data.hasWifi && g_data.hasLan) {
            connected = TRUE;
            adapterTitle = L"Wi-Fi & LAN";
        } else if (g_data.hasWifi) {
            connected = TRUE;
            adapterTitle = L"Wi-Fi";
        } else if (g_data.hasLan) {
            connected = TRUE;
            adapterTitle = L"LAN (Ethernet)";
        } else {
            connected = FALSE;
            adapterTitle = Tr(L"Network Disconnected", L"Mạng: Không có kết nối");
        }
    }

    // Chấm tròn trạng thái kết nối
    HBRUSH dotBr = CreateSolidBrush(connected ? RGB(22, 163, 74) : RGB(148, 163, 184));
    HPEN   noPen = CreatePen(PS_NULL, 0, 0);
    oldB = SelectObject(memDC, dotBr);
    oldP = SelectObject(memDC, noPen);
    Ellipse(memDC, 14, 15, 23, 24);
    SelectObject(memDC, oldB);
    SelectObject(memDC, oldP);
    DeleteObject(dotBr);
    DeleteObject(noPen);

    RECT rHead = { 29, 9, w - 14, 30 };
    SelectObject(memDC, g_fTitle);
    SetTextColor(memDC, RGB(15, 23, 42));
    DrawTextW(memDC, adapterTitle, -1, &rHead, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    // 2. Khu vực tốc độ Up/Down thời gian thực
    int yNext = 0;
    BOOL dualActive = (g_data.mode == 0 && g_data.hasWifi && g_data.hasLan);

    if (dualActive) {
        WCHAR wd[24], wu[24], ld[24], lu[24];
        FormatSpeedPopup(g_data.wifiDown, g_data.useBits, wd, 24);
        FormatSpeedPopup(g_data.wifiUp,   g_data.useBits, wu, 24);
        FormatSpeedPopup(g_data.lanDown,  g_data.useBits, ld, 24);
        FormatSpeedPopup(g_data.lanUp,    g_data.useBits, lu, 24);

        RECT rCard = { 12, 34, w - 12, 102 };
        DrawRoundBox(memDC, rCard, RGB(255, 255, 255), RGB(226, 232, 240), 8);

        // Hàng Wi-Fi
        RECT r1Lbl = { 22, 42, 82, 64 };
        RECT r1Dn  = { 82, 42, 198, 64 };
        RECT r1Up  = { 200, 42, w - 22, 64 };
        SelectObject(memDC, g_fLabel);
        SetTextColor(memDC, RGB(71, 85, 105));
        DrawTextW(memDC, L"WI-FI", -1, &r1Lbl, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

        WCHAR buf[40];
        SelectObject(memDC, g_fRow);
        SetTextColor(memDC, RGB(14, 116, 144));
        _snwprintf(buf, 39, L"↓ %s", wd);
        DrawTextW(memDC, buf, -1, &r1Dn, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);

        SetTextColor(memDC, RGB(37, 99, 235));
        _snwprintf(buf, 39, L"↑ %s", wu);
        DrawTextW(memDC, buf, -1, &r1Up, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);

        // Đường kẻ mờ phân cách
        HPEN sepPen = CreatePen(PS_SOLID, 1, RGB(241, 245, 249));
        oldP = SelectObject(memDC, sepPen);
        MoveToEx(memDC, 22, 68, NULL);
        LineTo(memDC, w - 22, 68);
        SelectObject(memDC, oldP);
        DeleteObject(sepPen);

        // Hàng LAN
        RECT r2Lbl = { 22, 72, 82, 94 };
        RECT r2Dn  = { 82, 72, 198, 94 };
        RECT r2Up  = { 200, 72, w - 22, 94 };
        SelectObject(memDC, g_fLabel);
        SetTextColor(memDC, RGB(71, 85, 105));
        DrawTextW(memDC, L"LAN", -1, &r2Lbl, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

        SelectObject(memDC, g_fRow);
        SetTextColor(memDC, RGB(14, 116, 144));
        _snwprintf(buf, 39, L"↓ %s", ld);
        DrawTextW(memDC, buf, -1, &r2Dn, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);

        SetTextColor(memDC, RGB(37, 99, 235));
        _snwprintf(buf, 39, L"↑ %s", lu);
        DrawTextW(memDC, buf, -1, &r2Up, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);

        yNext = 112;
    } else {
        double curDown = 0.0, curUp = 0.0;
        if (g_data.mode == 1) {
            curDown = g_data.wifiDown; curUp = g_data.wifiUp;
        } else if (g_data.mode == 2) {
            curDown = g_data.lanDown;  curUp = g_data.lanUp;
        } else if (g_data.hasWifi) {
            curDown = g_data.wifiDown; curUp = g_data.wifiUp;
        } else if (g_data.hasLan) {
            curDown = g_data.lanDown;  curUp = g_data.lanUp;
        }

        WCHAR dStr[24], uStr[24];
        FormatSpeedPopup(curDown, g_data.useBits, dStr, 24);
        FormatSpeedPopup(curUp,   g_data.useBits, uStr, 24);

        int mid = w / 2;
        RECT rDnCard = { 12, 34, mid - 5, 92 };
        RECT rUpCard = { mid + 5, 34, w - 12, 92 };
        DrawRoundBox(memDC, rDnCard, RGB(255, 255, 255), RGB(226, 232, 240), 8);
        DrawRoundBox(memDC, rUpCard, RGB(255, 255, 255), RGB(226, 232, 240), 8);

        RECT rDnLbl = { rDnCard.left + 10, rDnCard.top + 6,  rDnCard.right - 10, rDnCard.top + 22 };
        RECT rDnVal = { rDnCard.left + 10, rDnCard.top + 24, rDnCard.right - 10, rDnCard.bottom - 6 };
        SelectObject(memDC, g_fLabel);
        SetTextColor(memDC, RGB(14, 116, 144));
        DrawTextW(memDC, L"↓ DOWNLOAD", -1, &rDnLbl, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
        SelectObject(memDC, g_fBig);
        SetTextColor(memDC, RGB(15, 23, 42));
        DrawTextW(memDC, dStr, -1, &rDnVal, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

        RECT rUpLbl = { rUpCard.left + 10, rUpCard.top + 6,  rUpCard.right - 10, rUpCard.top + 22 };
        RECT rUpVal = { rUpCard.left + 10, rUpCard.top + 24, rUpCard.right - 10, rUpCard.bottom - 6 };
        SelectObject(memDC, g_fLabel);
        SetTextColor(memDC, RGB(37, 99, 235));
        DrawTextW(memDC, L"↑ UPLOAD", -1, &rUpLbl, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
        SelectObject(memDC, g_fBig);
        SetTextColor(memDC, RGB(15, 23, 42));
        DrawTextW(memDC, uStr, -1, &rUpVal, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

        yNext = 102;
    }

    // 3. Khu vực tốc độ từng ứng dụng (ngay bên dưới tốc độ Up/Down)
    HPEN divPen = CreatePen(PS_SOLID, 1, RGB(226, 232, 240));
    oldP = SelectObject(memDC, divPen);
    MoveToEx(memDC, 12, yNext, NULL);
    LineTo(memDC, w - 12, yNext);
    SelectObject(memDC, oldP);
    DeleteObject(divPen);

    int ySec = yNext + 8;
    RECT rSecTitle = { 14, ySec, 178, ySec + 18 };
    SelectObject(memDC, g_fLabel);
    SetTextColor(memDC, RGB(100, 116, 139));
    DrawTextW(memDC, Tr(L"ACTIVE APPS", L"ỨNG DỤNG ĐANG DÙNG"),
              -1, &rSecTitle, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    if (g_data.appStatus == APPMON_OK) {
        RECT rColDn = { 176, ySec, 248, ySec + 18 };
        RECT rColUp = { 250, ySec, w - 14, ySec + 18 };
        SetTextColor(memDC, RGB(14, 116, 144));
        DrawTextW(memDC, L"↓ Down", -1, &rColDn, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);
        SetTextColor(memDC, RGB(37, 99, 235));
        DrawTextW(memDC, L"↑ Up", -1, &rColUp, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);

        int yRow = ySec + 22;
        if (g_data.appCount == 0) {
            RECT rEmpty = { 14, yRow, w - 14, yRow + 24 };
            SelectObject(memDC, g_fSub);
            SetTextColor(memDC, RGB(148, 163, 184));
            DrawTextW(memDC, Tr(L"No active application traffic", L"Chưa có ứng dụng truyền tải mạng"),
                      -1, &rEmpty, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        } else {
            int maxShow = (g_data.appCount > 6) ? 6 : g_data.appCount;
            for (int i = 0; i < maxShow; i++) {
                RECT rBg = { 12, yRow, w - 12, yRow + 23 };
                if (i % 2 == 0) {
                    DrawRoundBox(memDC, rBg, RGB(255, 255, 255), RGB(241, 245, 249), 6);
                }

                WCHAR aDn[24], aUp[24];
                FormatSpeedPopup(g_data.apps[i].downBps, g_data.useBits, aDn, 24);
                FormatSpeedPopup(g_data.apps[i].upBps,   g_data.useBits, aUp, 24);

                RECT rName = { 18,  yRow, 174, yRow + 23 };
                RECT rDn   = { 176, yRow, 248, yRow + 23 };
                RECT rUp   = { 250, yRow, w - 16, yRow + 23 };

                SelectObject(memDC, g_fRow);
                SetTextColor(memDC, RGB(30, 41, 59));
                DrawTextW(memDC, g_data.apps[i].name, -1, &rName,
                          DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

                SetTextColor(memDC, (g_data.apps[i].downBps >= 1.0) ? RGB(14, 116, 144) : RGB(148, 163, 184));
                DrawTextW(memDC, aDn, -1, &rDn, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);

                SetTextColor(memDC, (g_data.apps[i].upBps >= 1.0) ? RGB(37, 99, 235) : RGB(148, 163, 184));
                DrawTextW(memDC, aUp, -1, &rUp, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);

                yRow += 25;
            }
        }
    } else if (g_data.appStatus == APPMON_NEED_ADMIN) {
        RECT rInfo = { 14, ySec + 20, w - 14, ySec + 42 };
        SelectObject(memDC, g_fSub);
        SetTextColor(memDC, RGB(100, 116, 139));
        DrawTextW(memDC,
                  Tr(L"Requires Administrator privileges to track per-app speed.",
                     L"Cần quyền Admin để xem tốc độ từng ứng dụng."),
                  -1, &rInfo, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

        g_adminBtnRect.left   = 14;
        g_adminBtnRect.top    = ySec + 46;
        g_adminBtnRect.right  = w - 14;
        g_adminBtnRect.bottom = ySec + 74;
        g_adminBtnVisible     = TRUE;

        COLORREF btnFill   = g_adminBtnHover ? RGB(12, 95, 118) : RGB(14, 116, 144);
        COLORREF btnBorder = RGB(12, 95, 118);
        DrawRoundBox(memDC, g_adminBtnRect, btnFill, btnBorder, 6);

        SelectObject(memDC, g_fBtn);
        SetTextColor(memDC, RGB(255, 255, 255));
        DrawTextW(memDC,
                  Tr(L"Enable Per-App Monitor (Admin)", L"Bật xem theo ứng dụng (Admin)"),
                  -1, &g_adminBtnRect, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    } else {
        RECT rErr = { 14, ySec + 22, w - 14, ySec + 46 };
        SelectObject(memDC, g_fSub);
        SetTextColor(memDC, RGB(220, 38, 38));
        DrawTextW(memDC,
                  Tr(L"Unable to start ETW network monitor.", L"Không thể khởi động bộ theo dõi mạng ETW."),
                  -1, &rErr, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    }

    BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);
    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);

    EndPaint(hwnd, &ps);
}

static LRESULT CALLBACK PopupWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            g_fTitle = CreateFontW(-14, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
            g_fLabel = CreateFontW(-11, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
            g_fBig   = CreateFontW(-18, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
            g_fRow   = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
            g_fSub   = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
            g_fBtn   = CreateFontW(-12, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
            return 0;

        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT:
            PaintPopup(hwnd);
            return 0;

        case WM_MOUSEMOVE: {
            POINT pt = { (SHORT)LOWORD(lParam), (SHORT)HIWORD(lParam) };
            BOOL overBtn = g_adminBtnVisible && PtInRect(&g_adminBtnRect, pt);
            if (overBtn != g_adminBtnHover) {
                g_adminBtnHover = overBtn;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            SetCursor(LoadCursorW(NULL, overBtn ? IDC_HAND : IDC_ARROW));
            g_lastHoverTick = GetTickCount64();
            return 0;
        }

        case WM_LBUTTONUP: {
            POINT pt = { (SHORT)LOWORD(lParam), (SHORT)HIWORD(lParam) };
            if (g_adminBtnVisible && PtInRect(&g_adminBtnRect, pt)) {
                TrayPopup_Hide();
                if (g_hOwner && IsWindow(g_hOwner)) {
                    PostMessageW(g_hOwner, WM_POPUP_REQ_ADMIN, 0, 0);
                }
            }
            return 0;
        }

        case WM_TIMER:
            if (wParam == TIMER_HOVER_CHECK && g_visible) {
                POINT pt;
                GetCursorPos(&pt);

                RECT popupRc;
                GetWindowRect(hwnd, &popupRc);
                InflateRect(&popupRc, 6, 6);

                RECT trayHit = g_trayAnchor;
                InflateRect(&trayHit, 14, 14);

                if (PtInRect(&popupRc, pt) || PtInRect(&trayHit, pt)) {
                    g_lastHoverTick = GetTickCount64();
                } else if ((GetTickCount64() - g_lastHoverTick) >= HOVER_HIDE_DELAY_MS) {
                    TrayPopup_Hide();
                }
            }
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, TIMER_HOVER_CHECK);
            if (g_fTitle) { DeleteObject(g_fTitle); g_fTitle = NULL; }
            if (g_fLabel) { DeleteObject(g_fLabel); g_fLabel = NULL; }
            if (g_fBig)   { DeleteObject(g_fBig);   g_fBig   = NULL; }
            if (g_fRow)   { DeleteObject(g_fRow);   g_fRow   = NULL; }
            if (g_fSub)   { DeleteObject(g_fSub);   g_fSub   = NULL; }
            if (g_fBtn)   { DeleteObject(g_fBtn);   g_fBtn   = NULL; }
            g_hPopup = NULL;
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void TrayPopup_Init(HWND hOwner, HINSTANCE hInst, UINT trayUid) {
    g_hOwner  = hOwner;
    g_hInst   = hInst;
    g_trayUid = trayUid;

    const WCHAR CLASS_NAME[] = L"NetSpeedMonitorTrayPopupWnd";
    WNDCLASSEXW wc = {0};
    wc.cbSize        = sizeof(WNDCLASSEXW);
    wc.style         = CS_DROPSHADOW;
    wc.lpfnWndProc   = PopupWndProc;
    wc.hInstance     = hInst;
    wc.hCursor       = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = CLASS_NAME;
    RegisterClassExW(&wc);

    g_hPopup = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        CLASS_NAME, L"",
        WS_POPUP,
        0, 0, POPUP_W, 180,
        NULL, NULL, hInst, NULL
    );
}

void TrayPopup_OnTrayHover(void) {
    if (!g_hPopup) return;
    g_lastHoverTick = GetTickCount64();
    if (!g_visible) {
        g_visible = TRUE;
        g_adminBtnHover = FALSE;
        PositionAndResizePopup(TRUE);
        InvalidateRect(g_hPopup, NULL, FALSE);
        SetTimer(g_hPopup, TIMER_HOVER_CHECK, 150, NULL);
    }
}

void TrayPopup_Toggle(void) {
    if (g_visible) TrayPopup_Hide();
    else           TrayPopup_OnTrayHover();
}

void TrayPopup_Hide(void) {
    if (!g_hPopup || !g_visible) return;
    g_visible = FALSE;
    g_adminBtnHover = FALSE;
    KillTimer(g_hPopup, TIMER_HOVER_CHECK);
    ShowWindow(g_hPopup, SW_HIDE);
}

void TrayPopup_Update(const TrayPopupData *data) {
    if (!data) return;
    g_data = *data;
    if (g_hPopup && g_visible) {
        PositionAndResizePopup(FALSE);
        InvalidateRect(g_hPopup, NULL, FALSE);
    }
}

void TrayPopup_RefreshLanguage(void) {
    if (g_hPopup && g_visible) {
        InvalidateRect(g_hPopup, NULL, FALSE);
    }
}

void TrayPopup_Cleanup(void) {
    TrayPopup_Hide();
    if (g_hPopup && IsWindow(g_hPopup)) {
        DestroyWindow(g_hPopup);
        g_hPopup = NULL;
    }
}