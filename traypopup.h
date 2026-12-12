#ifndef TRAYPOPUP_H
#define TRAYPOPUP_H

#include <windows.h>
#include "appmon.h"

#define WM_POPUP_REQ_ADMIN (WM_USER + 20)

typedef struct {
    int          mode;       // 0=Auto, 1=Wi-Fi, 2=LAN
    BOOL         useBits;
    BOOL         hasWifi;
    BOOL         hasLan;
    double       wifiDown;
    double       wifiUp;
    double       lanDown;
    double       lanUp;
    AppMonStatus appStatus;
    int          appCount;
    AppNetUsage  apps[APPMON_MAX_APPS];
} TrayPopupData;

void TrayPopup_Init(HWND hOwner, HINSTANCE hInst, UINT trayUid);
void TrayPopup_OnTrayHover(void);
void TrayPopup_Toggle(void);
void TrayPopup_Hide(void);
void TrayPopup_Update(const TrayPopupData *data);
void TrayPopup_RefreshLanguage(void);
void TrayPopup_Cleanup(void);

#endif // TRAYPOPUP_H