<p align="center">
  <b>English</b> | <a href="README.vi.md">Tiếng Việt</a>
</p>

# NetSpeedMonitor

An ultra-lightweight Windows utility written in pure C (Win32 API, WinHTTP & ETW) that monitors real-time Wi-Fi and LAN network speeds from the System Tray, tracks per-application network bandwidth, and includes a built-in multi-threaded Internet Speedtest. Fully standalone and compatible with Windows 10, Windows 11, and future Windows versions.

## Available Editions

This repository provides two editions under **Releases** so you can choose the experience that fits your needs:

| Feature | Standard Edition (`v1.0`) | Per-App Edition (Latest) |
| :--- | :---: | :---: |
| Real-time Wi-Fi & LAN speed | ✅ | ✅ |
| Built-in Cloudflare Speedtest | ✅ | ✅ |
| Bilingual UI (English / Vietnamese) | ✅ | ✅ |
| Start with Windows (no Admin needed) | ✅ | ✅ |
| Hover Display | Native Windows Tooltip | Custom GDI Tray Popup |
| **Real-time Per-App Speed (TCP/UDP)** | ❌ | ✅ *(Optional Admin)* |

- Choose **Standard Edition (`v1.0`)** if you prefer the most minimal footprint with a native system tooltip and zero Administrator prompts.
- Choose **Per-App Edition (Latest)** if you want to see which specific apps are consuming your bandwidth right below the live Download/Upload speeds.

## Key Features

### Real-Time System Tray Monitoring
- **Flexible Wi-Fi & LAN Detection:** Automatically reads physical Wi-Fi and Ethernet (LAN) adapters using 64-bit Windows IP Helper counters (`GetIfTable2`), filtering out virtual, VPN, and loopback interfaces.
- **Instant Hover Display:** Hover over the taskbar tray icon to view real-time Download and Upload speeds (updated every second). Automatically displays Wi-Fi, LAN, or both simultaneously when active.
- **Customizable Modes & Units:** Right-click the tray icon to switch between **Auto (Wi-Fi & LAN)**, **Wi-Fi Only**, or **LAN Only**, and toggle between **KB/s–MB/s** and **Kbps–Mbps**.

### Real-Time Per-App Network Monitoring *(Per-App Edition)*
- **Live Per-App Traffic List:** Displays the top bandwidth-consuming applications right below the total Up/Down speeds inside a flicker-free, double-buffered GDI tray popup.
- **Accurate Kernel-Level Tracking (ETW):** Uses a dedicated `Microsoft-Windows-Kernel-Network` ETW real-time trace session to accurately measure both **TCP and UDP** traffic across **IPv4 and IPv6** (capturing browsers/QUIC, streaming, games, and background services) while excluding local loopback (`127.0.0.1` / `::1`) and never conflicting with Task Manager or Resource Monitor.
- **Smart Process Grouping:** Automatically merges multi-process applications (such as multiple `chrome.exe` or `msedge.exe` tabs) into a single clean row sorted by total bandwidth usage.
- **On-Demand Administrator Elevation:** Runs normally without Administrator privileges (preserving seamless auto-startup). Click **Enable Per-App Monitor (Admin)** directly inside the popup or tray menu whenever you want to activate per-app tracking.

### Built-In Internet Speedtest
- **4 Key Metrics:** Measures **Download** (Mbps & ≈ MB/s), **Upload** (Mbps & ≈ MB/s), **Ping** (ms), and **Jitter** (ms) using Cloudflare's global network (`speed.cloudflare.com`).
- **Accurate Multi-Threaded Engine:** Uses native Windows `WinHTTP` over HTTPS with 4 concurrent threads (6 seconds per transfer phase, discarding the initial 0.8s TCP slow-start warm-up) for reliable results without bundling heavy libraries.
- **Flicker-Free Native UI:** Compact double-buffered Win32 window displaying live updating metrics, progress bar, **Cancel / Test Again**, and **Close** controls. Runs on background threads so tray monitoring never freezes.

### Usability & System Integration
- **Bilingual Interface (EN / VI):** Defaults to **English** with instant switching to **Vietnamese** across the tray display, context menu, and Speedtest window. The selected language is automatically saved in the Windows Registry (`HKCU\Software\NetSpeedMonitor`).
- **Start with Windows:** Toggle auto-startup directly from the right-click menu (`HKCU\...\Run`) without requiring Administrator privileges.
- **Reliable & Portable:** Packaged as a single standalone `.exe` with zero external dependencies, single-instance protection, and automatic tray icon recovery if Windows Explorer restarts.

## Download & Usage
1. Go to the **Releases** section on the right sidebar of this repository.
2. Download `NetSpeedMonitor.exe` from either the **Latest (Per-App Edition)** release or **`v1.0` (Standard Edition)**.
3. Run the `.exe` directly (if Windows hides the new tray icon, click the `^` arrow on the right side of the taskbar and drag the icon out to pin it).
4. **Controls:**
   - **Hover** (or **left-click** on Per-App Edition) on the tray icon to view real-time network speeds and active applications.
   - Click **Enable Per-App Monitor (Admin)** in the popup or right-click menu *(Per-App Edition)* to grant ETW permission for per-app speed tracking.
   - **Double-click** the tray icon (or right-click → **Internet Speedtest**) to run a speed test.
   - **Right-click** the tray icon to switch adapter mode, speed unit, language (**English / Tiếng Việt**), or toggle **Start with Windows**.

> **Note:** Closing the Speedtest window cancels any ongoing test and hides the window while keeping the tray monitor running in the background. To quit completely, right-click the tray icon and select **Exit**.

## Project Structure
```text
NetSpeedMonitor/
├── main.c          # System tray app, Wi-Fi/LAN monitoring, menu, elevation, Registry settings
├── appmon.c        # ETW per-process network monitor (TCP/UDP, IPv4/IPv6) [Per-App Edition]
├── appmon.h        # Per-app monitor declarations [Per-App Edition]
├── traypopup.c     # Double-buffered GDI floating tray popup UI [Per-App Edition]
├── traypopup.h     # Tray popup declarations [Per-App Edition]
├── speedtest.c     # Multi-threaded WinHTTP speedtest engine & GDI UI window
├── speedtest.h     # Speedtest module declarations
├── lang.h          # Bilingual EN/VI string helper
├── resource.rc     # Embedded application icon & Windows version metadata
├── build.py        # Python build script (icon generator + ziglang cc compiler)
└── icon.png        # Source application icon (optional)
```

## Build from Source
Requires Python 3 installed on your machine (no Visual Studio or MinGW installation needed):

```bash
pip install ziglang pillow
python build.py
```

Once completed, `NetSpeedMonitor.exe` will be generated in the project's root directory and launched automatically.

## Customizing the App Icon
`build.py` automatically embeds the icon into the `.exe` in the following priority order: `icon.png` → `app.ico` → built-in generated icon. To use your own icon before running `python build.py`, choose **one of the three options** below:

1. **Using a PNG image (Recommended – easiest):**
   - Prepare a square `.png` image (transparent background recommended, at least `256×256` px for crisp rendering).
   - Overwrite the existing `icon.png` in the project directory.
   - Run `python build.py` — the script automatically converts `icon.png` into a multi-resolution `app.ico` (`16×16`, `32×32`, `48×48`, `256×256`) and embeds it into the `.exe`.

2. **Using an existing `.ico` file:**
   - **Delete `icon.png`** from the project directory (otherwise the script will overwrite `app.ico` using `icon.png`).
   - Copy your `.ico` file into the project directory and rename it to `app.ico`.
   - Run `python build.py`.

3. **Using the auto-generated minimal icon:**
   - Delete both `icon.png` and `app.ico` from the project directory.
   - Run `python build.py` to generate a minimal Up/Down arrow icon automatically.

> **Note:** If File Explorer still shows the old icon after rebuilding due to the Windows Icon Cache, simply copy `NetSpeedMonitor.exe` to another folder or rename the file to refresh the icon immediately.