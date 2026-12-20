<div align="center">

<img src="assets/sysmon.svg" alt="SysMon Logo" width="128" height="128" style="border-radius: 50%;" />

# SysMon

**A clean, fast system monitor for Linux — understand your computer at a glance.**

[![Download](https://img.shields.io/badge/Download-v1.2-0EA5E9?style=for-the-badge&labelColor=0B1F3A)](https://github.com/Magpiny/sysmon/releases)
[![Website](https://img.shields.io/badge/Website-Live%20Showcase-38BDF8?style=for-the-badge&labelColor=0B1F3A)](https://magpiny.github.io/sysmon/)
[![License](https://img.shields.io/badge/License-MIT-38BDF8?style=for-the-badge&labelColor=0B1F3A)](LICENSE)

</div>

---

## What SysMon Does

**SysMon** gives you a clear, distraction-free view of everything happening on your Linux machine. Whether you want to check why your fan spun up, close a frozen app, find out what is filling up your drive, or browse your installed software, SysMon puts it all in one calm, responsive window — with automatic **Light and Dark Mode**.

---

## Showcase

### 1. System Information (`Ctrl+1`)
See your processor activity, memory usage, whole-drive storage space, operating system details, uptime, and laptop battery health in one clean dashboard.

![SysMon — System Information](assets/tab1.png)

### 2. Running Apps & Processes (`Ctrl+2`)
Spot heavy apps immediately with real application icons, instant search, one-click sorting, and quick buttons to safely close or force-quit unresponsive tasks. You can also export the current list to a spreadsheet file.

![SysMon — Processes](assets/tab2.png)

### 3. Visual Disk Usage (`Ctrl+3`)
Find out what is taking up space on your drive in under a second. Explore your folders through an interactive ring map, pick any drive or folder, and double-click to zoom deeper.

![SysMon — Disk Usage](assets/tab3.png)

### 4. Hardware, Network & More (`Ctrl+4`)
Track live download and upload speeds over the last minute, watch individual processor cores, inspect all connected storage drives, and check your display, graphics, motherboard, and audio devices.

![SysMon — Hardware & Telemetry](assets/tab4.png)

### 5. Installed Applications (`Ctrl+5`)
Browse and search every app and package installed on your computer — works automatically on Arch, Ubuntu, Debian, Linux Mint, Fedora, and more. Double-click any item for a clean detail card with a clickable homepage link.

![SysMon — Installed Applications](assets/tab5.png)

---

## Installation

### Arch Linux, CachyOS & Manjaro (AUR)
```bash
yay -S sysinfoviewer
# Launch from your app menu or run:
sysmon
```

### Ubuntu, Debian & Linux Mint (`.deb`)
Download the `.deb` file from [GitHub Releases](https://github.com/Magpiny/sysmon/releases), then install it:
```bash
sudo apt install ./sysmon_1.2_amd64.deb
```

### Fedora, RHEL & AlmaLinux (`.rpm`)
Download the `.rpm` file from [GitHub Releases](https://github.com/Magpiny/sysmon/releases), then install it:
```bash
sudo dnf install ./sysmon-1.2-1.x86_64.rpm
```

### Any Linux Distro (`AppImage`)
Download the `.AppImage` from [GitHub Releases](https://github.com/Magpiny/sysmon/releases) — no installation needed:
```bash
chmod +x SysMon-1.2-x86_64.AppImage
./SysMon-1.2-x86_64.AppImage
```

---

## Helpful Shortcuts

| Shortcut | What It Does |
| :--- | :--- |
| `Ctrl+1` .. `Ctrl+5` | Jump directly to any of the 5 views |
| `Ctrl+T` | Switch between Dark Mode and Light Mode |
| `F5` | Refresh all views |
| `Ctrl+Q` | Quit SysMon |

---

## Links & License

- **Website & Interactive Showcase**: [https://magpiny.github.io/sysmon/](https://magpiny.github.io/sysmon/)
- **Releases & Downloads**: [https://github.com/Magpiny/sysmon/releases](https://github.com/Magpiny/sysmon/releases)
- **Previous Version**: The older `sysinfoviewer` (`v0.3.4`) remains preserved on the [`main`](https://github.com/Magpiny/sysmon/tree/main) branch.
- **License**: Released under the [MIT License](LICENSE).
