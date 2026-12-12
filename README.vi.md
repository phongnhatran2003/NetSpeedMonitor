<p align="center">
  <a href="README.md">English</a> | <b>Tiếng Việt</b>
</p>

# NetSpeedMonitor

Tiện ích Windows siêu nhẹ viết bằng C thuần (Win32 API, WinHTTP & ETW) giúp theo dõi tốc độ mạng Wi-Fi và cổng LAN theo thời gian thực ngay tại khay hệ thống (System Tray), hiển thị tốc độ mạng của từng ứng dụng đang chạy và tích hợp sẵn công cụ đo tốc độ Internet (Speedtest) đa luồng. Chạy độc lập hoàn toàn trên Windows 10, Windows 11 và các phiên bản Windows mới hơn.

## Các phiên bản phát hành

Kho lưu trữ duy trì song song hai phiên bản trong mục **Releases** để bạn lựa chọn theo nhu cầu sử dụng:

| Tính năng | Bản Tiêu chuẩn (`v1.0`) | Bản Theo dõi từng App (Mới nhất) |
| :--- | :---: | :---: |
| Theo dõi tốc độ Wi-Fi & LAN thời gian thực | ✅ | ✅ |
| Đo tốc độ Internet (Cloudflare Speedtest) | ✅ | ✅ |
| Giao diện song ngữ (Tiếng Anh / Tiếng Việt) | ✅ | ✅ |
| Khởi động cùng Windows (không cần Admin) | ✅ | ✅ |
| Kiểu hiển thị khi rê chuột | Tooltip mặc định Windows | Cửa sổ nổi GDI tùy biến |
| **Hiển thị tốc độ từng ứng dụng (TCP/UDP)** | ❌ | ✅ *(Cấp quyền Admin tùy chọn)* |

- Chọn **Bản Tiêu chuẩn (`v1.0`)** nếu bạn muốn sự tối giản tuyệt đối, dùng Tooltip mặc định của hệ thống và hoàn toàn không cần quyền Administrator.
- Chọn **Bản Theo dõi từng App (Mới nhất)** nếu bạn muốn xem chi tiết ứng dụng nào đang chiếm băng thông ngay bên dưới tốc độ Download/Upload thời gian thực.

## Tính năng chính

### Theo dõi tốc độ mạng thời gian thực tại khay hệ thống
- **Tự động nhận diện Wi-Fi & LAN:** Đọc trực tiếp bộ đếm 64-bit (`GetIfTable2`) của card Wi-Fi và cổng mạng dây (Ethernet) vật lý đang hoạt động, tự động lọc bỏ các card mạng ảo, VPN và Loopback.
- **Hiển thị tức thì khi rê chuột:** Rê chuột vào biểu tượng trên thanh Taskbar để xem tốc độ tải xuống (Download) và tải lên (Upload) cập nhật mỗi giây; tự động hiển thị Wi-Fi, LAN hoặc đồng thời cả hai khi đang kết nối song song.
- **Tùy chỉnh linh hoạt:** Nhấp chuột phải vào biểu tượng để chuyển chế độ (**Tự động / Chỉ đọc Wi-Fi / Chỉ đọc cổng LAN**) và đổi đơn vị đo (**KB/s–MB/s** hoặc **Kbps–Mbps**).

### Hiển thị tốc độ mạng theo từng ứng dụng *(Bản Theo dõi từng App)*
- **Danh sách ứng dụng ngay dưới tổng tốc độ:** Hiển thị các ứng dụng đang tiêu thụ băng thông nhiều nhất ngay bên dưới thẻ Download/Upload trong một cửa sổ nổi GDI chống nháy (Double Buffering), không cướp tiêu điểm cửa sổ đang làm việc.
- **Đo chính xác ở tầng nhân Windows (ETW):** Sử dụng phiên `Microsoft-Windows-Kernel-Network` độc lập để đo trọn vẹn cả lưu lượng **TCP lẫn UDP** trên **IPv4 và IPv6** (bắt chính xác trình duyệt/QUIC, xem video, game online, tiến trình nền), tự lọc lưu lượng nội bộ loopback (`127.0.0.1` / `::1`) và không xung đột khi mở song song Task Manager hay Resource Monitor.
- **Gộp tiến trình thông minh:** Tự động gộp các ứng dụng chạy nhiều tiến trình cùng tên (như nhiều tab `chrome.exe` hoặc `msedge.exe`) thành một dòng gọn gàng và sắp xếp giảm dần theo băng thông tiêu thụ.
- **Nâng quyền Admin linh hoạt khi cần:** Mặc định khởi chạy bình thường không cần quyền Admin (giữ hoạt động mượt mà cho tính năng Khởi động cùng Windows). Khi cần xem tốc độ từng ứng dụng, chỉ cần bấm nút **Bật xem theo ứng dụng (Admin)** ngay trên cửa sổ nổi hoặc trong menu chuột phải.

### Tích hợp đo tốc độ Internet (Speedtest)
- **Đầy đủ 4 chỉ số:** Đo **Download** (Mbps & ≈ MB/s), **Upload** (Mbps & ≈ MB/s), **Ping** (ms) và **Jitter** (ms) qua hạ tầng máy chủ toàn cầu của Cloudflare (`speed.cloudflare.com`).
- **Đo đa luồng chính xác & gọn nhẹ:** Sử dụng thư viện `WinHTTP` có sẵn của Windows qua HTTPS với 4 luồng chạy song song (6 giây cho mỗi chiều Download/Upload, tự bỏ qua 0.8 giây tăng tốc TCP ban đầu) mà không cần nhúng thêm thư viện nặng.
- **Giao diện GDI mượt mà:** Cửa sổ đo nhỏ gọn vẽ bằng kỹ thuật chống nháy, hiển thị số nhảy trực tiếp, thanh tiến trình, nút **Hủy / Đo lại** và nút **Đóng**. Quá trình đo chạy trên luồng nền riêng nên không làm gián đoạn việc theo dõi tốc độ dưới thanh Taskbar.

### Tiện ích & Tích hợp hệ thống
- **Hỗ trợ song ngữ (Tiếng Anh / Tiếng Việt):** Mặc định hiển thị **Tiếng Anh**, cho phép chuyển đổi tức thì sang **Tiếng Việt** trên toàn bộ giao diện khay hệ thống, menu chuột phải và cửa sổ Speedtest. Ngôn ngữ đã chọn được tự động lưu vào Registry (`HKCU\Software\NetSpeedMonitor`).
- **Khởi động cùng Windows:** Bật/tắt chế độ tự chạy khi mở máy ngay trên menu chuột phải (`HKCU\...\Run`) mà không cần quyền Administrator.
- **Ổn định & Đóng gói gọn:** Chỉ gồm 1 file `.exe` duy nhất không cần cài đặt hay thư viện phụ trợ, tự ngăn mở trùng lặp nhiều phiên bản và tự khôi phục biểu tượng nếu Windows Explorer khởi động lại.

## Cách tải và sử dụng ngay
1. Truy cập mục **Releases** ở cột bên phải của kho lưu trữ này.
2. Tải file `NetSpeedMonitor.exe` của phiên bản bạn muốn (**Mới nhất – Bản Theo dõi từng App** hoặc **`v1.0` – Bản Tiêu chuẩn**).
3. Chạy trực tiếp file `.exe` (nếu Windows ẩn biểu tượng mới, bấm mũi tên `^` ở góc phải thanh Taskbar và kéo icon ra ngoài để cố định).
4. **Thao tác nhanh:**
   - **Rê chuột** (hoặc **bấm chuột trái** trên bản Theo dõi từng App) vào biểu tượng trên thanh Taskbar để xem tốc độ mạng hiện tại và danh sách ứng dụng đang dùng mạng.
   - Bấm **Bật xem theo ứng dụng (Admin)** trên cửa sổ nổi hoặc menu chuột phải *(bản Theo dõi từng App)* để cấp quyền ETW theo dõi băng thông từng tiến trình.
   - **Nhấp đúp chuột trái** vào biểu tượng (hoặc nhấp chuột phải → **Đo tốc độ Internet**) để mở cửa sổ Speedtest.
   - **Nhấp chuột phải** vào biểu tượng để đổi chế độ Wi-Fi/LAN, đơn vị đo, ngôn ngữ (**English / Tiếng Việt**) hoặc bật/tắt **Khởi động cùng Windows**.

> **Lưu ý:** Bấm **Đóng** trên cửa sổ Speedtest sẽ hủy tiến trình đo (nếu đang chạy) và ẩn cửa sổ, ứng dụng vẫn tiếp tục chạy ngầm theo dõi mạng dưới khay hệ thống. Để tắt hẳn phần mềm, nhấp chuột phải vào biểu tượng và chọn **Thoát (Exit)**.

## Cấu trúc dự án
```text
NetSpeedMonitor/
├── main.c          # Ứng dụng khay hệ thống, đọc Wi-Fi/LAN, menu, nâng quyền, lưu Registry
├── appmon.c        # Bộ theo dõi băng thông từng ứng dụng bằng ETW (TCP/UDP) [Bản Theo dõi từng App]
├── appmon.h        # Khai báo giao tiếp module theo dõi ứng dụng [Bản Theo dõi từng App]
├── traypopup.c     # Giao diện cửa sổ nổi GDI chống nháy tại khay hệ thống [Bản Theo dõi từng App]
├── traypopup.h     # Khai báo giao tiếp cửa sổ nổi [Bản Theo dõi từng App]
├── speedtest.c     # Lõi đo tốc độ đa luồng bằng WinHTTP & giao diện cửa sổ GDI
├── speedtest.h     # Khai báo giao tiếp module Speedtest
├── lang.h          # Hàm hỗ trợ chuyển đổi song ngữ EN/VI
├── resource.rc     # Khai báo nhúng icon và thông tin phiên bản vào file .exe
├── build.py        # Script Python tự tạo icon và biên dịch bằng ziglang cc
└── icon.png        # Ảnh nguồn icon ứng dụng (tùy chọn)
```

## Tự biên dịch từ mã nguồn
Chỉ cần máy đã cài sẵn Python 3 (không cần cài Visual Studio hay MinGW):

```bash
pip install ziglang pillow
python build.py
```

Sau khi chạy xong, file `NetSpeedMonitor.exe` sẽ được tạo ngay trong thư mục gốc của dự án và tự khởi chạy.

## Hướng dẫn thay thế Icon khi tự biên dịch
File `build.py` sẽ tự động nhúng icon vào file `.exe` theo thứ tự ưu tiên: `icon.png` → `app.ico` → icon mẫu tự vẽ. Nếu bạn muốn đổi sang icon của riêng mình, hãy thực hiện **1 trong 3 cách** sau trước khi chạy `python build.py`:

1. **Dùng ảnh PNG (Khuyên dùng – đơn giản nhất):**
   - Chuẩn bị một ảnh vuông định dạng `.png` (nên dùng nền trong suốt, độ phân giải tối thiểu `256×256` px để hiển thị sắc nét).
   - Chép đè lên file `icon.png` trong thư mục dự án.
   - Chạy `python build.py` — script sẽ tự chuyển `icon.png` sang `app.ico` đa kích thước (`16×16`, `32×32`, `48×48`, `256×256`) và nhúng thẳng vào file `.exe`.

2. **Dùng trực tiếp file `.ico` có sẵn:**
   - **Xóa file `icon.png`** trong thư mục dự án (để tránh script tự lấy lại `icon.png` ghi đè lên `app.ico`).
   - Chép file `.ico` của bạn vào thư mục dự án và đổi tên thành `app.ico`.
   - Chạy `python build.py`.

3. **Dùng icon mặc định tự vẽ bằng code:**
   - Xóa cả hai file `icon.png` và `app.ico` trong thư mục dự án.
   - Chạy `python build.py` để script tự tạo một biểu tượng mũi tên Up/Down tối giản.

> **Lưu ý:** Nếu sau khi biên dịch lại mà File Explorer vẫn hiển thị icon cũ do bộ nhớ đệm (Icon Cache) của Windows, chỉ cần sao chép file `NetSpeedMonitor.exe` sang một thư mục khác hoặc đổi tên file, biểu tượng mới sẽ hiển thị ngay lập tức.