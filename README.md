<p align="center">
<img src=https://github.com/PartialVolume/ShredOS_Nwipe_Hotplug_Monitor/blob/main/assets/nwipe-monitor.png>
</p>

**STATUS - CURRENTLY IN DEVELOPMENT** Only use for review, testing and submitting issues and suggestions, I'm currently building for Linux, but a Windows version will also be available once I've released version 1.0

## Purpose

**ShredOS/Nwipe HotPlug Monitor** is a desktop monitoring utility built with Qt6 and C++ for tracking multiple systems running the **ShredOS Parallel Nwipe Manager** (`hotplug.c`) over HTTP (`/api/status`). When managing a bank of erasure nodes or hotplug drive enclosures, operators need an immediate, at-a-glance view of which machines are actively wiping drives, which are idle, and which have completed drives ready to swap.

## Key Capabilities

* **At-a-glance status grid:** Displays configured hosts in a colour-coded grid (`Wiping`, `Idle`, and `Swap Ready`) with live summary counts for each state and optional pulsing on swap-ready nodes.
* **Per-host and per-bay inspection:** Shows host details (hostname, port, UUID, chassis serial, and wipe/ready/failed drive counts) in the selection bar, and displays a callout tooltip with per-bay drive size, model, serial number, and status on hover or pin.
* **Background polling:** Runs HTTP status polling on a worker thread every 2 seconds by default when hosts are configured, with manual toggle and immediate poll controls.
* **Server management and subnet discovery:** Lets operators add or remove hosts manually, load or save `servers.json` configuration files, and scan an IPv4 range on a chosen port to discover Nwipe Manager instances.
* **Persistent settings:** Remembers user preferences across sessions, including polling state, swap-alert flashing, and the active server configuration file path.

---

## Usage Notes

* **Tooltip focus handling:** Pinned tooltips remain visible while working inside the monitor window and hide automatically if the window is minimised or loses application focus.

## Build

### Building and Installing on Debian / Ubuntu

**Supported distributions:** Debian 12 (Bookworm) or newer, Ubuntu 24.04 (Noble) or newer, and derivatives.

#### 1. Install Build Environment and Dependencies

Update your package lists and install the C++ toolchain, CMake, `pkg-config`, Git, Qt6 development libraries (Widgets, Network, SQL/SQLite), and `poppler-qt6`:

```bash
sudo apt update
sudo apt install -y \
    build-essential \
    cmake \
    pkg-config \
    git \
    qt6-base-dev \
    libqt6sql6-sqlite \
    libpoppler-qt6-dev
```
(Note: libqt6sql6-sqlite is required at runtime so Qt6 can load the QSQLITE database driver for the wipe history database.)

#### Clone The Nwipe Monitor Repository
```
git clone [https://github.com/PartialVolume/ShredOS_Nwipe_Hotplug_Monitor.git](https://github.com/PartialVolume/ShredOS_Nwipe_Hotplug_Monitor.git)
cd ShredOS_Nwipe_Hotplug_Monitor
```
#### Configure and build
```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```
#### Install (optional)
The application runs as a normal user and does not require root/admin privileges, including when polling servers or importing PDFs.

To install it system-wide into /usr/bin/ (requires sudo only for the copy step):
```
sudo install -m 755 build/nwipe_monitor /usr/bin/nwipe_monitor
```

To install it for the current user only (no sudo required):
```
install -Dm755 build/nwipe_monitor ~/.local/bin/nwipe_monitor
```

To run
```
nwipe_monitor
```
#### Wayland Users (KDE Plasma / GNOME)
If you are running on a Wayland desktop session and want the floating server tooltips to overhang outside the main window border with accurate left/right placement, launch the application using the XCB (XWayland) backend:
```
QT_QPA_PLATFORM=xcb nwipe_monitor
```
#### And if you also want sudo cmake --install build to work out of the box, add:
```
install(TARGETS nwipe_monitor RUNTIME DESTINATION /usr/bin)
```
Note: If editing CMakeLists.txt, run rm -rf build && cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j

<img width="1615" height="959" alt="Screenshot_20261223_001714" src="https://github.com/user-attachments/assets/13bbd38e-418a-40e2-b56c-cde556dcbbd9" />



[ShredOS-Nwipe-HotPlug-Monitor.webm-reduced.webm](https://github.com/user-attachments/assets/d12c81d5-78f4-4f8c-a76b-1f10435709e9)
