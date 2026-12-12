#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <ws2ipdef.h>
#include <windows.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <shellapi.h>
#include <stdio.h>
#include <wchar.h>
#include "lang.h"
#include "speedtest.h"

#define IDI_APP_ICON      101
#define WM_TRAYICON       (WM_USER + 1)
#define TIMER_UPDATE      1

#define IDM_MODE_AUTO     1001
#define IDM_MODE_WIFI     1002
#define IDM_MODE_LAN      1003
#define IDM_UNIT_BYTES    1004
#define IDM_UNIT_BITS     1005
#define IDM_AUTOSTART     1006
#define IDM_EXIT          1007
#define IDM_SPEEDTEST     1008
#define IDM_LANG_EN       1009
#define IDM_LANG_VI       1010

#define REG_RUN_PATH      L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define REG_SETTINGS_PATH L"Software\\NetSpeedMonitor"
#define REG_APP_NAME      L"NetSpeedMonitor"

typedef enum {
    MODE_AUTO = 0,
    MODE_WIFI = 1,
    MODE_LAN  = 2
} MonitorMode;

AppLang g_lang = LANG_EN; // Mặc định: Tiếng Anh

static HINSTANCE       g_hInst = NULL;
static NOTIFYICONDATAW g_nid   = {0};
static UINT            g_wmTaskbarCreated = 0;

static MonitorMode g_mode    = MODE_AUTO;
static BOOL        g_useBits = FALSE;

static BOOL      g_hasSample   = FALSE;
static ULONGLONG g_lastTick    = 0;
static ULONG64   g_prevWifiIn  = 0, g_prevWifiOut = 0;
static ULONG64   g_prevLanIn   = 0, g_prevLanOut  = 0;

// Đọc ngôn ngữ đã lưu từ Registry (mặc định English nếu chưa từng thiết lập)
static void LoadSavedLanguage(void) {
    HKEY hKey = NULL;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, REG_SETTINGS_PATH, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        g_lang = LANG_EN;
        return;
    }

    DWORD val = 0;
    DWORD type = 0;
    DWORD size = sizeof(val);
    if (RegQueryValueExW(hKey, L"Language", NULL, &type, (BYTE *)&val, &size) == ERROR_SUCCESS
        && type == REG_DWORD) {
        g_lang = (val == 1) ? LANG_VI : LANG_EN;
    } else {
        g_lang = LANG_EN;
    }

    RegCloseKey(hKey);
}

// Lưu lựa chọn ngôn ngữ vào Registry
static void SaveLanguage(AppLang lang) {
    HKEY hKey = NULL;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, REG_SETTINGS_PATH, 0, NULL,
                        0, KEY_SET_VALUE, NULL, &hKey, NULL) != ERROR_SUCCESS) {
        return;
    }

    DWORD val = (lang == LANG_VI) ? 1 : 0;
    RegSetValueExW(hKey, L"Language", 0, REG_DWORD, (const BYTE *)&val, sizeof(val));
    RegCloseKey(hKey);
}

// Kiểm tra ứng dụng đã được bật khởi động cùng Windows chưa
static BOOL IsAutoStartEnabled(void) {
    HKEY hKey = NULL;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, REG_RUN_PATH, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return FALSE;
    }

    DWORD type = 0;
    DWORD size = 0;
    LONG res = RegQueryValueExW(hKey, REG_APP_NAME, NULL, &type, NULL, &size);
    RegCloseKey(hKey);

    return (res == ERROR_SUCCESS && type == REG_SZ && size > sizeof(WCHAR));
}

// Bật hoặc tắt chế độ khởi động cùng Windows (không cần quyền Admin)
static BOOL SetAutoStart(BOOL enable) {
    HKEY hKey = NULL;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, REG_RUN_PATH, 0, KEY_SET_VALUE, &hKey) != ERROR_SUCCESS) {
        return FALSE;
    }

    LONG res;
    if (enable) {
        WCHAR exePath[MAX_PATH];
        DWORD len = GetModuleFileNameW(NULL, exePath, MAX_PATH);
        if (len == 0 || len >= MAX_PATH) {
            RegCloseKey(hKey);
            return FALSE;
        }

        WCHAR quotedPath[MAX_PATH + 4];
        _snwprintf(quotedPath, MAX_PATH + 3, L"\"%s\"", exePath);
        quotedPath[MAX_PATH + 3] = L'\0';

        DWORD byteSize = (DWORD)((wcslen(quotedPath) + 1) * sizeof(WCHAR));
        res = RegSetValueExW(hKey, REG_APP_NAME, 0, REG_SZ, (const BYTE *)quotedPath, byteSize);
    } else {
        res = RegDeleteValueW(hKey, REG_APP_NAME);
        if (res == ERROR_FILE_NOT_FOUND) {
            res = ERROR_SUCCESS;
        }
    }

    RegCloseKey(hKey);
    return (res == ERROR_SUCCESS);
}

static void FormatSpeed(double bytesPerSec, WCHAR *outBuf, size_t bufLen) {
    double val = g_useBits ? (bytesPerSec * 8.0) : bytesPerSec;
    const WCHAR *unitsBytes[] = { L"B/s", L"KB/s", L"MB/s", L"GB/s" };
    const WCHAR *unitsBits[]  = { L"bps", L"Kbps", L"Mbps", L"Gbps" };
    const WCHAR **units = g_useBits ? unitsBits : unitsBytes;
    double step = g_useBits ? 1000.0 : 1024.0;

    int idx = 0;
    while (val >= step && idx < 3) {
        val /= step;
        idx++;
    }
    _snwprintf(outBuf, bufLen - 1, L"%.1f %s", val, units[idx]);
    outBuf[bufLen - 1] = L'\0';
}

static void ReadNetworkCounters(
    BOOL *hasWifi, ULONG64 *wifiIn, ULONG64 *wifiOut,
    BOOL *hasLan,  ULONG64 *lanIn,  ULONG64 *lanOut
) {
    *hasWifi = FALSE; *wifiIn = 0; *wifiOut = 0;
    *hasLan  = FALSE; *lanIn  = 0; *lanOut  = 0;

    PMIB_IF_TABLE2 pTable = NULL;
    if (GetIfTable2(&pTable) != NO_ERROR || pTable == NULL) {
        return;
    }

    for (ULONG i = 0; i < pTable->NumEntries; i++) {
        MIB_IF_ROW2 *row = &pTable->Table[i];

        if (!row->InterfaceAndOperStatusFlags.HardwareInterface) continue;
        if (row->OperStatus != IfOperStatusUp) continue;

        if (row->Type == IF_TYPE_IEEE80211) {
            *hasWifi = TRUE;
            *wifiIn  += row->InOctets;
            *wifiOut += row->OutOctets;
        } else if (row->Type == IF_TYPE_ETHERNET_CSMACD) {
            *hasLan = TRUE;
            *lanIn  += row->InOctets;
            *lanOut += row->OutOctets;
        }
    }

    FreeMibTable(pTable);
}

static void UpdateTraySpeed(void) {
    BOOL hasWifi = FALSE, hasLan = FALSE;
    ULONG64 curWifiIn = 0, curWifiOut = 0;
    ULONG64 curLanIn  = 0, curLanOut  = 0;

    ReadNetworkCounters(&hasWifi, &curWifiIn, &curWifiOut,
                        &hasLan,  &curLanIn,  &curLanOut);

    ULONGLONG now = GetTickCount64();
    double wifiDown = 0.0, wifiUp = 0.0;
    double lanDown  = 0.0, lanUp  = 0.0;

    if (g_hasSample && now > g_lastTick) {
        double dt = (double)(now - g_lastTick) / 1000.0;
        if (dt > 0.1) {
            if (curWifiIn  >= g_prevWifiIn)  wifiDown = (double)(curWifiIn  - g_prevWifiIn)  / dt;
            if (curWifiOut >= g_prevWifiOut) wifiUp   = (double)(curWifiOut - g_prevWifiOut) / dt;
            if (curLanIn   >= g_prevLanIn)   lanDown  = (double)(curLanIn   - g_prevLanIn)   / dt;
            if (curLanOut  >= g_prevLanOut)  lanUp    = (double)(curLanOut  - g_prevLanOut)  / dt;
        }
    }

    g_prevWifiIn  = curWifiIn;  g_prevWifiOut = curWifiOut;
    g_prevLanIn   = curLanIn;   g_prevLanOut  = curLanOut;
    g_lastTick    = now;
    g_hasSample   = TRUE;

    WCHAR wDown[32], wUp[32], lDown[32], lUp[32];
    FormatSpeed(wifiDown, wDown, 32);
    FormatSpeed(wifiUp,   wUp,   32);
    FormatSpeed(lanDown,  lDown, 32);
    FormatSpeed(lanUp,    lUp,   32);

    if (g_mode == MODE_WIFI) {
        if (hasWifi) {
            _snwprintf(g_nid.szTip, 127, L"Wi-Fi\nDown: %s\nUp: %s", wDown, wUp);
        } else {
            _snwprintf(g_nid.szTip, 127, L"%s", Tr(L"Wi-Fi: Not connected", L"Wi-Fi: Chưa kết nối"));
        }
    } else if (g_mode == MODE_LAN) {
        if (hasLan) {
            _snwprintf(g_nid.szTip, 127, L"LAN (Ethernet)\nDown: %s\nUp: %s", lDown, lUp);
        } else {
            _snwprintf(g_nid.szTip, 127, L"%s", Tr(L"LAN: Cable disconnected", L"LAN: Chưa cắm cáp"));
        }
    } else {
        if (hasWifi && hasLan) {
            _snwprintf(g_nid.szTip, 127,
                L"Wi-Fi | ↓ %s  ↑ %s\nLAN   | ↓ %s  ↑ %s",
                wDown, wUp, lDown, lUp);
        } else if (hasWifi) {
            _snwprintf(g_nid.szTip, 127, L"Wi-Fi\nDown: %s\nUp: %s", wDown, wUp);
        } else if (hasLan) {
            _snwprintf(g_nid.szTip, 127, L"LAN (Ethernet)\nDown: %s\nUp: %s", lDown, lUp);
        } else {
            _snwprintf(g_nid.szTip, 127, L"%s", Tr(L"Network: Disconnected", L"Mạng: Không có kết nối"));
        }
    }
    g_nid.szTip[127] = L'\0';

    g_nid.uFlags = NIF_TIP;
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
}

static void ShowContextMenu(HWND hwnd) {
    HMENU hMenu = CreatePopupMenu();
    if (!hMenu) return;

    AppendMenuW(hMenu, MF_STRING, IDM_SPEEDTEST,
                Tr(L"Internet Speedtest", L"Đo tốc độ Internet (Speedtest)"));
    SetMenuDefaultItem(hMenu, IDM_SPEEDTEST, FALSE);
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);

    AppendMenuW(hMenu, MF_STRING, IDM_MODE_AUTO, Tr(L"Auto (Wi-Fi & LAN)", L"Tự động (Wi-Fi & LAN)"));
    AppendMenuW(hMenu, MF_STRING, IDM_MODE_WIFI, Tr(L"Wi-Fi Only", L"Chỉ đọc Wi-Fi"));
    AppendMenuW(hMenu, MF_STRING, IDM_MODE_LAN,  Tr(L"LAN Only", L"Chỉ đọc cổng LAN"));
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);

    AppendMenuW(hMenu, MF_STRING, IDM_UNIT_BYTES, Tr(L"Unit: KB/s, MB/s", L"Đơn vị: KB/s, MB/s"));
    AppendMenuW(hMenu, MF_STRING, IDM_UNIT_BITS,  Tr(L"Unit: Kbps, Mbps", L"Đơn vị: Kbps, Mbps"));
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);

    // Menu con chọn ngôn ngữ (English / Tiếng Việt)
    HMENU hLangMenu = CreatePopupMenu();
    if (hLangMenu) {
        AppendMenuW(hLangMenu, MF_STRING, IDM_LANG_EN, L"English");
        AppendMenuW(hLangMenu, MF_STRING, IDM_LANG_VI, L"Tiếng Việt");
        CheckMenuRadioItem(hLangMenu, IDM_LANG_EN, IDM_LANG_VI,
                           (g_lang == LANG_VI) ? IDM_LANG_VI : IDM_LANG_EN, MF_BYCOMMAND);
        AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hLangMenu, Tr(L"Language", L"Ngôn ngữ"));
    }

    UINT autoStartFlags = MF_STRING | (IsAutoStartEnabled() ? MF_CHECKED : MF_UNCHECKED);
    AppendMenuW(hMenu, autoStartFlags, IDM_AUTOSTART,
                Tr(L"Start with Windows", L"Khởi động cùng Windows"));

    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hMenu, MF_STRING, IDM_EXIT, Tr(L"Exit", L"Thoát"));

    CheckMenuRadioItem(hMenu, IDM_MODE_AUTO, IDM_MODE_LAN,
                       IDM_MODE_AUTO + (UINT)g_mode, MF_BYCOMMAND);
    CheckMenuRadioItem(hMenu, IDM_UNIT_BYTES, IDM_UNIT_BITS,
                       g_useBits ? IDM_UNIT_BITS : IDM_UNIT_BYTES, MF_BYCOMMAND);

    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(hMenu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd, NULL);
    PostMessageW(hwnd, WM_NULL, 0, 0);

    DestroyMenu(hMenu);
}

static void AddTrayIcon(HWND hwnd) {
    g_nid.cbSize = sizeof(NOTIFYICONDATAW);
    g_nid.hWnd   = hwnd;
    g_nid.uID    = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon  = (HICON)LoadImageW(
        g_hInst,
        MAKEINTRESOURCEW(IDI_APP_ICON),
        IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON),
        GetSystemMetrics(SM_CYSMICON),
        LR_DEFAULTCOLOR
    );
    _snwprintf(g_nid.szTip, 127, L"%s",
               Tr(L"NetSpeed Monitor - Initializing...", L"NetSpeed Monitor - Đang khởi tạo..."));
    g_nid.szTip[127] = L'\0';
    Shell_NotifyIconW(NIM_ADD, &g_nid);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (g_wmTaskbarCreated != 0 && msg == g_wmTaskbarCreated) {
        AddTrayIcon(hwnd);
        return 0;
    }

    switch (msg) {
        case WM_CREATE:
            LoadSavedLanguage();
            g_wmTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
            AddTrayIcon(hwnd);
            UpdateTraySpeed();
            SetTimer(hwnd, TIMER_UPDATE, 1000, NULL);
            return 0;

        case WM_TIMER:
            if (wParam == TIMER_UPDATE) {
                UpdateTraySpeed();
            }
            return 0;

        case WM_TRAYICON:
            if (lParam == WM_RBUTTONUP) {
                ShowContextMenu(hwnd);
            } else if (lParam == WM_LBUTTONDBLCLK) {
                Speedtest_Open(hwnd, g_hInst);
            }
            return 0;

        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case IDM_SPEEDTEST:  Speedtest_Open(hwnd, g_hInst); break;
                case IDM_MODE_AUTO:  g_mode = MODE_AUTO; UpdateTraySpeed(); break;
                case IDM_MODE_WIFI:  g_mode = MODE_WIFI; UpdateTraySpeed(); break;
                case IDM_MODE_LAN:   g_mode = MODE_LAN;  UpdateTraySpeed(); break;
                case IDM_UNIT_BYTES: g_useBits = FALSE;  UpdateTraySpeed(); break;
                case IDM_UNIT_BITS:  g_useBits = TRUE;   UpdateTraySpeed(); break;
                case IDM_LANG_EN:
                    g_lang = LANG_EN;
                    SaveLanguage(g_lang);
                    UpdateTraySpeed();
                    Speedtest_RefreshLanguage();
                    break;
                case IDM_LANG_VI:
                    g_lang = LANG_VI;
                    SaveLanguage(g_lang);
                    UpdateTraySpeed();
                    Speedtest_RefreshLanguage();
                    break;
                case IDM_AUTOSTART:  SetAutoStart(!IsAutoStartEnabled()); break;
                case IDM_EXIT:       DestroyWindow(hwnd); break;
            }
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, TIMER_UPDATE);
            Speedtest_Cleanup();
            Shell_NotifyIconW(NIM_DELETE, &g_nid);
            if (g_nid.hIcon) DestroyIcon(g_nid.hIcon);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    (void)hPrevInstance; (void)lpCmdLine; (void)nCmdShow;

    HANDLE hMutex = CreateMutexW(NULL, TRUE, L"Local\\NetSpeedMonitor_SingleInstance");
    if (hMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(hMutex);
        return 0;
    }

    g_hInst = hInstance;
    const WCHAR CLASS_NAME[] = L"NetSpeedMonitorHiddenWnd";

    WNDCLASSEXW wc = {0};
    wc.cbSize        = sizeof(WNDCLASSEXW);
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInstance;
    wc.lpszClassName = CLASS_NAME;

    if (!RegisterClassExW(&wc)) {
        if (hMutex) CloseHandle(hMutex);
        return 1;
    }

    HWND hwnd = CreateWindowExW(
        0, CLASS_NAME, L"NetSpeedMonitor",
        0, 0, 0, 0, 0,
        NULL, NULL, hInstance, NULL
    );

    if (!hwnd) {
        if (hMutex) CloseHandle(hMutex);
        return 1;
    }

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (hMutex) CloseHandle(hMutex);
    return (int)msg.wParam;
}