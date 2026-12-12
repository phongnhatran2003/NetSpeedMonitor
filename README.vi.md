<div align="center">

# NetSpeedMonitor

**Tiện ích theo dõi tốc độ mạng & Speedtest siêu nhẹ cho Windows viết bằng C thuần**

[![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%7C%2011%2B-0078D6?style=flat-square&logo=windows)](https://github.com/phongnhatran2003/NetSpeedMonitor/releases)
[![Language](https://img.shields.io/badge/Language-Pure%20C%20(Win32)-555555?style=flat-square&logo=c)](#cấu-trúc-mã-nguồn)
[![Compiler](https://img.shields.io/badge/Build-Zig%20CC-F7A41D?style=flat-square&logo=zig)](#tự-biên-dịch-hai-phiên-bản)
[![Release](https://img.shields.io/github/v/release/phongnhatran2003/NetSpeedMonitor?style=flat-square&color=16A34A&label=Release)](https://github.com/phongnhatran2003/NetSpeedMonitor/releases)
[![License](https://img.shields.io/badge/License-MIT-0E7490?style=flat-square)](LICENSE)

[English](README.md) · **Tiếng Việt**

[Phiên bản](#phiên-bản-phát-hành) • [Tính năng](#tính-năng-nổi-bật) • [Sử dụng](#hướng-dẫn-sử-dụng) • [Tự biên dịch](#tự-biên-dịch-hai-phiên-bản) • [Đổi Icon](#tùy-biến-icon-cá-nhân) • [Mã nguồn](#cấu-trúc-mã-nguồn)

</div>

---

**NetSpeedMonitor** là tiện ích khay hệ thống (System Tray) đóng gói trong một file `.exe` duy nhất, xây dựng trực tiếp trên **Win32 API**, **IP Helper (`GetIfTable2`)**, **WinHTTP** và **ETW** — không cần cài đặt, không phụ thuộc thư viện hay runtime bên ngoài.

## Phiên bản phát hành

Cả hai phiên bản đều được duy trì trên **cùng một bộ mã nguồn** và phát hành song song tại mục [Releases](https://github.com/phongnhatran2003/NetSpeedMonitor/releases):

| Tính năng | Bản Tiêu chuẩn (Standard) | Bản Nâng cấp (Per-App) |
| :--- | :---: | :---: |
| Theo dõi tốc độ Wi-Fi & cổng LAN thời gian thực | ✅ | ✅ |
| Đo tốc độ Internet đa luồng Cloudflare (Down / Up / Ping / Jitter) | ✅ | ✅ |
| Giao diện song ngữ Anh – Việt (tự lưu Registry) | ✅ | ✅ |
| Khởi động cùng Windows (không cần quyền Admin) | ✅ | ✅ |
| Giao diện khi rê chuột | Tooltip mặc định Windows | Cửa sổ nổi GDI chống nháy |
| **Hiển thị tốc độ từng ứng dụng (TCP & UDP, IPv4 & IPv6)** | — | ✅ *(Cấp Admin khi cần)* |
| **Tự động gộp nhiều tiến trình cùng tên** *(ví dụ tab trình duyệt)* | — | ✅ |

- **Bản Tiêu chuẩn (Standard Edition):** Phù hợp nếu bạn ưa thích sự tối giản tuyệt đối, dùng Tooltip gốc của Windows và hoàn toàn không cần hộp thoại cấp quyền Admin.
- **Bản Nâng cấp (Per-App Edition):** Phù hợp nếu bạn muốn quan sát trực tiếp ứng dụng nào đang chiếm băng thông ngay bên dưới tốc độ Download/Upload thời gian thực.

## Tính năng nổi bật

### Theo dõi tốc độ mạng tại khay hệ thống
- **Tự động nhận diện phần cứng mạng:** Đọc trực tiếp bộ đếm 64-bit qua `GetIfTable2` của card Wi-Fi và cổng mạng dây (Ethernet) vật lý đang hoạt động, tự lọc bỏ card mạng ảo, VPN và Loopback.
- **Chế độ & Đơn vị linh hoạt:** Nhấp chuột phải vào biểu tượng để chuyển giữa **Tự động (Wi-Fi & LAN)**, **Chỉ đọc Wi-Fi** hoặc **Chỉ đọc cổng LAN**, cùng đơn vị **KB/s–MB/s** hoặc **Kbps–Mbps**.
- **Cập nhật hiển thị tức thì:** Đổi chế độ, đơn vị hoặc ngôn ngữ sẽ cập nhật giao diện ngay lập tức mà không làm gián đoạn hay đưa tốc độ đang đo về `0`.

### Theo dõi tốc độ mạng từng ứng dụng *(Bản Nâng cấp)*
- **Độ chính xác tầng nhân hệ thống (ETW):** Sử dụng phiên theo dõi thời gian thực `Microsoft-Windows-Kernel-Network` độc lập để ghi nhận trọn vẹn lưu lượng **TCP lẫn UDP** trên cả **IPv4 và IPv6** (trình duyệt/QUIC, xem video, game online, dịch vụ nền). Tự động loại trừ lưu lượng nội bộ loopback (`127.x.x.x` / `::1`) và không xung đột với Task Manager hay Resource Monitor.
- **Gộp tiến trình thông minh:** Tự gộp các ứng dụng chạy đa tiến trình cùng tên (như nhiều tab `chrome.exe` hoặc `msedge.exe`) vào một dòng gọn gàng, sắp xếp giảm dần theo tổng băng thông.
- **Cửa sổ nổi GDI mượt mà:** Vẽ bằng kỹ thuật chống nháy (Double Buffering), hiển thị ngay phía trên thanh Taskbar khi rê chuột hoặc bấm chuột trái mà không cướp tiêu điểm cửa sổ làm việc, tự ẩn gọn khi rời chuột.
- **Nâng quyền Admin linh hoạt theo nhu cầu:** Mặc định khởi chạy ở quyền thường (đảm bảo tính năng Khởi động cùng Windows hoạt động mượt mà). Bấm **Bật xem theo ứng dụng (Admin)** trên cửa sổ nổi hoặc menu chuột phải bất cứ khi nào cần bật đo từng app.

### Tích hợp đo tốc độ Internet (Speedtest)
- **Đầy đủ 4 thông số:** Đo **Download** (Mbps & ≈ MB/s), **Upload** (Mbps & ≈ MB/s), **Ping** (ms) và **Jitter** (ms) qua hạ tầng máy chủ Cloudflare (`speed.cloudflare.com`).
- **Lõi đo đa luồng WinHTTP:** Chạy 4 luồng HTTPS song song (6 giây mỗi chiều, bỏ qua 0.8 giây khởi động TCP đầu tiên) trên luồng nền riêng nên không làm đơ khay hệ thống.

### Tích hợp hệ thống Windows
- **Song ngữ Anh – Việt:** Mặc định hiển thị **Tiếng Anh**, chuyển đổi tức thì sang **Tiếng Việt** trên toàn bộ giao diện và lưu cấu hình tại `HKCU\Software\NetSpeedMonitor`.
- **Khởi động cùng Windows:** Bật/tắt tự chạy qua `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` ngay trong menu chuột phải, không yêu cầu quyền Administrator.
- **Hoạt động ổn định:** Chống mở trùng lặp nhiều cửa sổ và tự khôi phục biểu tượng nếu Windows Explorer khởi động lại.

## Hướng dẫn sử dụng

1. Tải file `NetSpeedMonitor.exe` của phiên bản mong muốn tại trang [Releases](https://github.com/phongnhatran2003/NetSpeedMonitor/releases).
2. Chạy trực tiếp file `.exe`, không cần cài đặt. *(Nếu Windows ẩn biểu tượng mới, bấm mũi tên `^` ở góc phải thanh Taskbar và kéo icon ra ngoài để cố định.)*

| Thao tác | Chức năng |
| :--- | :--- |
| **Rê chuột** *(hoặc bấm chuột trái ở bản Nâng cấp)* | Xem tốc độ Wi-Fi / LAN và danh sách ứng dụng đang dùng mạng |
| **Nhấp đúp chuột trái** vào biểu tượng | Mở cửa sổ đo tốc độ Internet (Cloudflare Speedtest) |
| **Nhấp chuột phải** vào biểu tượng | Đổi chế độ mạng, đơn vị, ngôn ngữ (**EN / VI**), khởi động cùng Windows, cấp quyền Admin hoặc Thoát |
| **Đóng** cửa sổ Speedtest | Hủy bài đo đang chạy (nếu có) và ẩn cửa sổ; ứng dụng vẫn tiếp tục chạy ngầm theo dõi mạng |

## Tự biên dịch hai phiên bản

Chỉ cần cài sẵn **Python 3** — không cần cài Visual Studio, MSVC hay MinGW.

### 1. Cài đặt công cụ biên dịch

```bash
pip install ziglang pillow
```

### 2. Chọn phiên bản muốn build và chạy lệnh

Script `build.py` tự động kiểm tra sự tồn tại của bộ 4 file module theo dõi từng ứng dụng (`appmon.h`, `appmon.c`, `traypopup.h`, `traypopup.c`) để tự kích hoạt cờ `-DENABLE_PER_APP` tương ứng:

#### Biên dịch Bản Nâng cấp *(Mặc định)*
Giữ nguyên toàn bộ file trong thư mục dự án và chạy:

```bash
python build.py
```

- Kết quả: Biên dịch `NetSpeedMonitor.exe` với `ENABLE_PER_APP=1` (cửa sổ nổi GDI + đo tốc độ từng ứng dụng qua ETW + nút nâng quyền Admin).

#### Biên dịch Bản Tiêu chuẩn
Xóa (hoặc di chuyển ra ngoài thư mục dự án) 4 file module đo từng ứng dụng trước khi chạy `build.py`:

```powershell
# PowerShell
Remove-Item appmon.h, appmon.c, traypopup.h, traypopup.c
python build.py
```

- Kết quả: Biên dịch `NetSpeedMonitor.exe` với `ENABLE_PER_APP=0` (chỉ dùng Tooltip gốc của Windows, lược bỏ hoàn toàn mã ETW và mã nâng quyền Admin).

> [!NOTE]
> Nếu file `NetSpeedMonitor.exe` cũ đang chạy dưới **quyền Administrator**, lệnh `taskkill` từ cửa sổ dòng lệnh thường sẽ không thể đóng tiến trình đó để ghi đè file mới. Hãy nhấp chuột phải vào biểu tượng khay hệ thống chọn **Thoát (Exit)** rồi chạy lại `python build.py`.

## Tùy biến Icon cá nhân

Script `build.py` tự động nhúng icon vào file `NetSpeedMonitor.exe` theo thứ tự ưu tiên sau:

```text
icon.png (tự chuyển đổi)  ──▶  app.ico (dùng trực tiếp)  ──▶  Icon mẫu tự vẽ
```

| Cách thực hiện | Thao tác trước khi chạy `python build.py` |
| :--- | :--- |
| **1. Dùng ảnh PNG *(Khuyên dùng)*** | Chuẩn bị ảnh vuông `.png` nền trong suốt (tối thiểu `256×256` px), chép đè thành `icon.png` tại thư mục gốc. Script sẽ tự tạo `app.ico` đa kích thước (`16`, `32`, `48`, `256` px) và nhúng vào `.exe`. |
| **2. Dùng file `.ico` có sẵn** | **Xóa file `icon.png`** trước (để tránh script lấy lại ảnh PNG ghi đè), chép icon của bạn vào thư mục gốc dưới tên `app.ico` rồi biên dịch. |
| **3. Dùng icon mặc định tối giản** | Xóa cả hai file `icon.png` và `app.ico`. Script `build.py` sẽ tự vẽ biểu tượng mũi tên Up/Down tối giản. |

> [!TIP]
> Nếu sau khi biên dịch lại mà File Explorer vẫn hiện biểu tượng cũ do bộ nhớ đệm (Icon Cache) của Windows, chỉ cần đổi tên file `NetSpeedMonitor.exe` hoặc sao chép sang thư mục khác để làm mới tức thì.

## Cấu trúc mã nguồn

```text
NetSpeedMonitor/
├── main.c          # Ứng dụng khay hệ thống, đọc Wi-Fi/LAN, tự động phân nhánh 2 phiên bản
├── speedtest.c     # Lõi đo tốc độ 4 luồng WinHTTP (Cloudflare) & giao diện GDI
├── speedtest.h     # Khai báo giao tiếp module Speedtest
├── lang.h          # Hàm hỗ trợ chuyển đổi song ngữ EN / VI
├── resource.rc     # Khai báo nhúng icon và thông tin phiên bản Windows
├── build.py        # Script tự nhận diện phiên bản, tạo icon và biên dịch bằng Zig CC
├── icon.png        # Ảnh nguồn icon tùy biến (tùy chọn)
│
│   # Module Bản Nâng cấp (xóa cả 4 file này để biên dịch Bản Tiêu chuẩn)
├── appmon.c        # Bộ theo dõi băng thông từng ứng dụng bằng ETW (TCP/UDP, IPv4/IPv6)
├── appmon.h        # Khai báo giao tiếp module theo dõi ứng dụng
├── traypopup.c     # Giao diện cửa sổ nổi GDI chống nháy tại khay hệ thống
└── traypopup.h     # Khai báo giao tiếp cửa sổ nổi
```

## Ủng hộ nhà phát triển

**NetSpeedMonitor** được phát triển miễn phí, mã nguồn mở, gọn nhẹ và không quảng cáo. Nếu tiện ích này hữu ích cho công việc hoặc nhu cầu theo dõi mạng hằng ngày của bạn, bạn có thể gửi ly cà phê ủng hộ tôi qua **PayPal** hoặc **chuyển khoản ngân hàng**:

- **PayPal:** [Ủng hộ qua PayPal](https://paypal.me/phongnhatran2003)
- **Ngân hàng (MB Bank):** Số tài khoản `977898888999` *(TRẦN PHONG NHÃ)*

## Giấy phép

Phát hành theo giấy phép mã nguồn mở [MIT License](LICENSE).
