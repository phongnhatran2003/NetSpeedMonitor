import os
import subprocess
import sys
from PIL import Image, ImageDraw

EXE_NAME = "NetSpeedMonitor.exe"
ICO_NAME = "app.ico"
PNG_SOURCE = "icon.png"


def ensure_icon():
    """Chuyển icon.png thành app.ico đa kích thước, hoặc tự vẽ icon mẫu nếu chưa có."""
    sizes = [(16, 16), (32, 32), (48, 48), (256, 256)]

    if os.path.exists(PNG_SOURCE):
        img = Image.open(PNG_SOURCE).convert("RGBA")
        img.save(ICO_NAME, format="ICO", sizes=sizes)
        print(f"[1/3] Đã tạo {ICO_NAME} từ {PNG_SOURCE}")
        return

    if os.path.exists(ICO_NAME):
        print(f"[1/3] Sử dụng sẵn {ICO_NAME}")
        return

    # Vẽ icon mẫu hình bo tròn màu xanh dương với 2 mũi tên Up/Down
    img = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)
    draw.rounded_rectangle([16, 16, 240, 240], radius=52, fill=(14, 116, 144, 255))
    # Mũi tên tải xuống (xanh lá nhạt)
    draw.polygon([(84, 196), (48, 136), (70, 136), (70, 68), (98, 68), (98, 136), (120, 136)],
                 fill=(74, 222, 128, 255))
    # Mũi tên tải lên (vàng cam)
    draw.polygon([(172, 60), (208, 120), (186, 120), (186, 188), (158, 188), (158, 120), (136, 120)],
                 fill=(251, 191, 36, 255))
    img.save(ICO_NAME, format="ICO", sizes=sizes)
    print(f"[1/3] Đã tự tạo icon mẫu {ICO_NAME}")


def stop_running_instance():
    """Đóng bản .exe cũ đang chạy để ghi đè file khi biên dịch lại."""
    subprocess.run(
        ["taskkill", "/F", "/IM", EXE_NAME],
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )


def compile_app():
    print(f"[2/3] Đang biên dịch {EXE_NAME} bằng ziglang cc...")
    cmd = [
        sys.executable, "-m", "ziglang", "cc",
        "-target", "x86_64-windows-gnu",
        "-std=c11",
        "-Os", "-s",
        "-Wl,--subsystem,windows",
        "main.c", "speedtest.c", "resource.rc",
        "-o", EXE_NAME,
        "-liphlpapi", "-lshell32", "-luser32", "-lgdi32", "-ladvapi32", "-lwinhttp",
    ]
    result = subprocess.run(cmd)
    if result.returncode != 0:
        print("Biên dịch thất bại. Kiểm tra lại thông báo lỗi ở trên.")
        sys.exit(result.returncode)

    size_kb = os.path.getsize(EXE_NAME) / 1024
    print(f"[3/3] Thành công! File: {EXE_NAME} | Dung lượng: {size_kb:.1f} KB ({size_kb/1024:.3f} MB)")


if __name__ == "__main__":
    ensure_icon()
    stop_running_instance()
    compile_app()

    # Khởi chạy ứng dụng ngay sau khi build
    os.startfile(os.path.abspath(EXE_NAME))
    print("Đã khởi chạy ứng dụng dưới khay hệ thống (góc phải thanh Taskbar).")
