#ifndef SPEEDTEST_H
#define SPEEDTEST_H

#include <windows.h>

void Speedtest_Open(HWND hOwner, HINSTANCE hInst);
void Speedtest_RefreshLanguage(void);
void Speedtest_Cleanup(void);

#endif // SPEEDTEST_H