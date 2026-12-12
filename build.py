import os
import subprocess
import sys
import time
from PIL import Image, ImageDraw

EXE_NAME = "NetSpeedMonitor.exe"
ICO_NAME = "app.ico"
PNG_SOURCE = "icon.png"

# Bộ 4 file thuộc module đo tốc độ từng ứng dụng (Per-App Edition)
PER_APP_FILES = ["appmon.h", "appmon.c", "traypopup.h", "traypopup.c"]


def detect_per_app_edition():
    """Trả về True nếu đủ 4 file Per-App (Bản Nâng cấp), False nếu đã xóa (Bản Tiêu chuẩn)."""
    existing = [f for f in PER_APP_FILES if os.path.exists(f)]
    missing = [f for f in PER_APP_FILES if not os.path.exists(f)]

    if not missing:
        return True

    if existing and missing:
        print(
            f"[Lưu ý] Thiếu file module đo từng app ({', '.join(missing)}). "
            f"Tự động chuyển sang biên dịch Bản Tiêu chuẩn (Standard Edition)."
        )
    return False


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

    img = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)
    draw.rounded_rectangle([16, 16, 240, 240], radius=52, fill=(14, 116, 144, 255))
    draw.polygon([(84, 196), (48, 136), (70, 136), (70, 68), (98, 68), (98, 136), (120, 136)],
                 fill=(74, 222, 128, 255))
    draw.polygon([(172, 60), (208, 120), (186, 120), (186, 188), (158, 188), (158, 120), (136, 120)],
                 fill=(251, 191, 36, 255))
    img.save(ICO_NAME, format="ICO", sizes=sizes)
    print(f"[1/3] Đã tự tạo icon mẫu {ICO_NAME}")


def stop_running_instance():
    """Đóng bản .exe cũ đang chạy và kiểm tra xem file có bị khóa bởi tiến trình Admin không."""
    subprocess.run(
        ["taskkill", "/F", "/IM", EXE_NAME],
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )

    if not os.path.exists(EXE_NAME):
        return

    for _ in range(10):
        try:
            with open(EXE_NAME, "r+b"):
                return
        except PermissionError:
            time.sleep(0.15)

    print(
        f"[Lỗi] Không thể ghi đè {EXE_NAME} vì tiến trình cũ đang chạy với quyền Administrator.\n"
        f"Hãy nhấp chuột phải vào biểu tượng khay hệ thống -> Thoát (Exit), rồi chạy lại build.py."
    )
    sys.exit(1)


def compile_app(is_per_app):
    edition_label = (
        "Bản Nâng cấp - Per-App Edition"
        if is_per_app
        else "Bản Tiêu chuẩn - Standard Edition"
    )
    print(f"[2/3] Đang biên dịch {EXE_NAME} ({edition_label}) bằng ziglang cc...")

    sources = ["main.c", "speedtest.c"]
    if is_per_app:
        sources.extend(["appmon.c", "traypopup.c"])
    sources.append("resource.rc")

    cmd = [
        sys.executable, "-m", "ziglang", "cc",
        "-target", "x86_64-windows-gnu",
        "-std=c11",
        "-Os", "-s",
        f"-DENABLE_PER_APP={1 if is_per_app else 0}",
        "-Wl,--subsystem,windows",
        *sources,
        "-o", EXE_NAME,
        "-liphlpapi", "-lshell32", "-luser32", "-lgdi32", "-ladvapi32", "-lwinhttp",
    ]
    result = subprocess.run(cmd)
    if result.returncode != 0:
        print("Biên dịch thất bại. Kiểm tra lại thông báo lỗi ở trên.")
        sys.exit(result.returncode)

    size_kb = os.path.getsize(EXE_NAME) / 1024
    print(
        f"[3/3] Thành công ({edition_label})! "
        f"File: {EXE_NAME} | Dung lượng: {size_kb:.1f} KB ({size_kb/1024:.3f} MB)"
    )


if __name__ == "__main__":
    is_per_app = detect_per_app_edition()
    ensure_icon()
    stop_running_instance()
    compile_app(is_per_app)

    os.startfile(os.path.abspath(EXE_NAME))
    print("Đã khởi chạy ứng dụng dưới khay hệ thống (góc phải thanh Taskbar).")