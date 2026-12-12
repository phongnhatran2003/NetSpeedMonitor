#ifndef APPMON_H
#define APPMON_H

#include <windows.h>

#define APPMON_MAX_APPS 8

typedef struct {
    WCHAR  name[64];
    double downBps;
    double upBps;
} AppNetUsage;

typedef enum {
    APPMON_OK = 0,
    APPMON_NEED_ADMIN,
    APPMON_ERROR
} AppMonStatus;

// Kiểm tra tiến trình hiện tại có quyền Administrator hay không
BOOL AppMon_IsElevated(void);

// Khởi động phiên ETW theo dõi lưu lượng mạng theo tiến trình (TCP/UDP, IPv4/IPv6)
AppMonStatus AppMon_Start(void);

// Dừng phiên ETW và dọn dẹp tài nguyên an toàn
void AppMon_Stop(void);

// Lấy trạng thái hiện tại của module theo dõi ứng dụng
AppMonStatus AppMon_GetStatus(void);

// Lấy mẫu tốc độ theo ứng dụng trong khoảng dtSec (giây), gộp theo tên .exe và sắp xếp giảm dần
int AppMon_Sample(double dtSec, AppNetUsage *outList, int maxItems);

#endif // APPMON_H