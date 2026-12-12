<div align="center">

# NetSpeedMonitor

**Ultra-lightweight standalone Windows network monitor & speedtest written in pure C**

[![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%7C%2011%2B-0078D6?style=flat-square&logo=windows)](https://github.com/phongnhatran2003/NetSpeedMonitor/releases)
[![Language](https://img.shields.io/badge/Language-Pure%20C%20(Win32)-555555?style=flat-square&logo=c)](#project-structure)
[![Compiler](https://img.shields.io/badge/Build-Zig%20CC-F7A41D?style=flat-square&logo=zig)](#build-from-source)
[![Release](https://img.shields.io/github/v/release/phongnhatran2003/NetSpeedMonitor?style=flat-square&color=16A34A&label=Release)](https://github.com/phongnhatran2003/NetSpeedMonitor/releases)
[![License](https://img.shields.io/badge/License-MIT-0E7490?style=flat-square)](LICENSE)

**English** · [Tiếng Việt](README.vi.md)

[Editions](#editions) • [Features](#features) • [Quick Start](#quick-start) • [Build from Source](#build-from-source) • [Custom App Icon](#custom-app-icon) • [Project Structure](#project-structure)

</div>

---

**NetSpeedMonitor** is a portable, single-file Windows System Tray utility built directly on native **Win32 API**, **IP Helper (`GetIfTable2`)**, **WinHTTP**, and **ETW**—requiring zero external runtimes, frameworks, or installation.

## Editions

Both editions are maintained from the **same codebase** and published side by side on the [Releases](https://github.com/phongnhatran2003/NetSpeedMonitor/releases) page:

| Capability | Standard Edition | Per-App Edition |
| :--- | :---: | :---: |
| Real-time Wi-Fi & Ethernet (LAN) monitoring | ✅ | ✅ |
| Multi-threaded Cloudflare Speedtest (Down / Up / Ping / Jitter) | ✅ | ✅ |
| Bilingual interface (English & Vietnamese, Registry-saved) | ✅ | ✅ |
| Start with Windows (zero Admin required) | ✅ | ✅ |
| Tray Hover Display | Native Windows Tooltip | Double-Buffered GDI Popup |
| **Live Per-App Speed (TCP & UDP, IPv4 & IPv6)** | — | ✅ *(On-demand Admin)* |
| **Smart Multi-Process Grouping** *(e.g. browser tabs)* | — | ✅ |

- **Standard Edition:** Built for minimalists who want the smallest possible footprint, a native system tooltip, and zero UAC/Administrator prompts.
- **Per-App Edition:** Built for visibility—displays the top bandwidth-consuming applications right beneath your live Download/Upload speeds inside a crisp floating popup.

## Features

### Real-Time System Tray Monitoring
- **Physical Adapter Detection:** Reads 64-bit network counters via `GetIfTable2` for active physical Wi-Fi and Ethernet adapters, automatically filtering out virtual, VPN, and loopback interfaces.
- **Flexible Modes & Units:** Right-click the tray icon to switch between **Auto (Wi-Fi & LAN)**, **Wi-Fi Only**, or **LAN Only**, and toggle between **KB/s–MB/s** and **Kbps–Mbps**.
- **Instant Display Refresh:** Switching modes, units, or language updates the display immediately without resetting the active measurement interval.

### Per-App Network Tracking *(Per-App Edition)*
- **Kernel-Level Accuracy (ETW):** Runs an isolated `Microsoft-Windows-Kernel-Network` real-time trace session to capture both **TCP and UDP** traffic across **IPv4 and IPv6** (browsers/QUIC, streaming, online games, background services). Excludes local loopback (`127.x.x.x` / `::1`) and never conflicts with Task Manager or Resource Monitor.
- **Clean Process Grouping:** Automatically aggregates multiple processes sharing the same executable name (such as `chrome.exe` or `msedge.exe`) into a single row sorted by total bandwidth.
- **Non-Intrusive Floating Popup:** Flicker-free double-buffered GDI card that appears on hover or click without stealing window focus, auto-hiding cleanly when the cursor leaves.
- **On-Demand Elevation:** Starts normally without Administrator privileges (keeping auto-startup seamless). Click **Enable Per-App Monitor (Admin)** inside the popup or tray menu whenever you want to activate per-app tracking.

### Built-In Internet Speedtest
- **4 Core Metrics:** Measures **Download** (Mbps & ≈ MB/s), **Upload** (Mbps & ≈ MB/s), **Ping** (ms), and **Jitter** (ms) against Cloudflare's global edge (`speed.cloudflare.com`).
- **4-Thread WinHTTP Engine:** Uses native Windows HTTPS sockets with 4 concurrent worker threads (6 seconds per phase, discarding the initial 0.8s TCP slow-start warm-up) on background threads so tray monitoring never stalls.

### Native Windows Integration
- **Bilingual UI (EN / VI):** Defaults to **English** and switches instantly to **Vietnamese** across the tray UI, context menu, and Speedtest window (`HKCU\Software\NetSpeedMonitor`).
- **Start with Windows:** Toggles `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` directly from the tray menu without requiring Administrator rights.
- **Resilient Runtime:** Enforces single-instance execution and automatically restores the tray icon if Windows Explorer restarts.

## Quick Start

1. Download `NetSpeedMonitor.exe` for your preferred edition from the [Releases](https://github.com/phongnhatran2003/NetSpeedMonitor/releases) page.
2. Run the executable directly—no installer needed. *(If Windows hides the icon in the overflow tray, click `^` on the taskbar and drag it out to pin it.)*

| Interaction | Action |
| :--- | :--- |
| **Hover** *(or Left-click in Per-App Edition)* | View live Wi-Fi / LAN speeds and active per-app bandwidth |
| **Double-click** tray icon | Open the built-in Cloudflare Speedtest window |
| **Right-click** tray icon | Switch mode, unit, language (**EN / VI**), auto-start, Admin mode, or Exit |
| **Close** Speedtest window | Cancels any active test and hides the window; tray monitoring continues |

## Build from Source

Only **Python 3** is required—no Visual Studio, MSVC, or MinGW installation needed.

### 1. Install Build Dependencies

```bash
pip install ziglang pillow
```

### 2. Choose Your Edition & Compile

`build.py` automatically detects the presence of the 4 Per-App module files (`appmon.h`, `appmon.c`, `traypopup.h`, `traypopup.c`) and sets `-DENABLE_PER_APP` accordingly:

#### Build Per-App Edition *(Default)*
Keep all repository files intact and run:

```bash
python build.py
```

- Output: `NetSpeedMonitor.exe` compiled with `ENABLE_PER_APP=1` (GDI tray popup + ETW per-app tracking + on-demand Admin elevation).

#### Build Standard Edition
Delete or move the 4 Per-App module files out of the project root before building:

```powershell
# PowerShell
Remove-Item appmon.h, appmon.c, traypopup.h, traypopup.c
python build.py
```

- Output: `NetSpeedMonitor.exe` compiled with `ENABLE_PER_APP=0` (native Windows tooltip only, zero ETW or elevation code included).

> [!NOTE]
> If a previously built `NetSpeedMonitor.exe` is currently running with **Administrator privileges**, `build.py` cannot terminate it from a standard terminal. Right-click the tray icon and choose **Exit** before running `python build.py`.

## Custom App Icon

`build.py` automatically embeds an application icon into `NetSpeedMonitor.exe` using the following priority chain:

```text
icon.png (auto-converted)  ──▶  app.ico (direct)  ──▶  Built-in generated icon
```

| Method | Steps Before Running `python build.py` |
| :--- | :--- |
| **1. Custom PNG *(Recommended)*** | Replace `icon.png` with your own square transparent `.png` (minimum `256×256` px). The build script automatically generates a multi-resolution `app.ico` (`16`, `32`, `48`, `256` px) and embeds it. |
| **2. Pre-made `.ico` File** | **Delete `icon.png`** first (so it does not overwrite your file), place your icon in the root folder as `app.ico`, then build. |
| **3. Built-in Minimal Icon** | Delete both `icon.png` and `app.ico`. `build.py` will programmatically render a clean Up/Down arrow icon. |

> [!TIP]
> If Windows File Explorer still displays the old icon after rebuilding due to the Windows Icon Cache, rename `NetSpeedMonitor.exe` or copy it to another folder to refresh the cached thumbnail immediately.

## Project Structure

```text
NetSpeedMonitor/
├── main.c          # System tray lifecycle, Wi-Fi/LAN counters, conditional dual-edition entry
├── speedtest.c     # 4-thread WinHTTP Cloudflare speedtest engine & GDI window
├── speedtest.h     # Speedtest module interface
├── lang.h          # Bilingual EN / VI inline string helper
├── resource.rc     # Embedded icon & Windows version metadata
├── build.py        # Auto-detecting dual-edition compiler & icon pipeline (Zig CC)
├── icon.png        # Optional custom PNG icon source
│
│   # Optional Per-App Edition modules (delete all 4 to compile Standard Edition)
├── appmon.c        # ETW per-process network tracer (TCP/UDP, IPv4/IPv6)
├── appmon.h        # Per-app monitor interface
├── traypopup.c     # Flicker-free double-buffered GDI floating tray popup
└── traypopup.h     # Tray popup interface
```

## Support the Developer

**NetSpeedMonitor** is free, open-source, and lightweight with zero ads or tracking. If it saves you time or helps monitor your network every day, consider buying me a coffee via **PayPal**:

- **PayPal:** [Donate via PayPal](https://paypal.me/phongnhatran2003)

Every contribution helps support ongoing maintenance, bug fixes, and future updates.

## License

Distributed under the [MIT License](LICENSE).
