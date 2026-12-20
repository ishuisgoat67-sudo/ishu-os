# Ishu OS

A complete desktop operating system for lightweight PCs. The whole ISO is
490 MB, it installs to disk, and it runs on machines with 1 GB of RAM —
about 290 MB used at idle on the desktop.

![Ishu Desktop](docs/screenshots/desktop.png)

## Download

**[Ishu OS 1.0 ISO (490 MB)](https://github.com/ishuisgoat67-sudo/ishu-os/releases/download/v1.0/Ishu-OS-1.0-amd64.iso)**

SHA-256: `8c45716de2321d7dd11263559ee9a0ddb0ae52d248d92618908f568999ce0d87`

## What it is

Ishu OS is built on a stripped Debian 13 base with the Linux kernel. The
desktop, dock, store, file manager, task manager, settings, search, login
screen and installer are Ishu's own, written in C++/Qt (`src/ishu-shell.cpp`,
about 3,200 lines) with original icons and wallpapers.

- **Liquid glass desktop** — translucent frosted top bar and floating dock,
  smooth magnification and popup animations, always on by default (turn it
  off in Settings if your PC lags)
- **Ishu Store** — the only store; 62 curated apps plus full search across
  .deb packages and Flatpak/Flathub. Browsers and Steam install in one tap,
  so the ISO stays small
- **Games** — Intel HD/UHD/Iris/Xe drivers, AMD and Nouveau, Vulkan,
  32-bit libraries and controller support ready for Steam
- **Video** — hardware decoding (VA-API) so YouTube plays smoothly without
  loading the CPU
- **Core apps** — Ishu Files, Ishu Tasks, Ishu Notes, Ishu Terminal,
  Ishu Settings, Ishu Search, Ishu Apps, Calculator, Clock, image viewer
- **Multitasking** — overview, Alt+Tab switcher, window snapping,
  4 workspaces, hot corners
- **Hardware** — Wi-Fi, Bluetooth audio, printer/scanner, Secure Boot
  support, BIOS and UEFI

## Screenshots

| | |
|---|---|
| ![Installer](docs/screenshots/installer.png) | ![Ishu Files](docs/screenshots/files.png) |
| ![Ishu Store](docs/screenshots/store.png) | ![Ishu Tasks](docs/screenshots/tasks.png) |
| ![Login](docs/screenshots/login.png) | ![Ishu Apps](docs/screenshots/apps.png) |
| ![Ishu Search](docs/screenshots/search.png) | ![Control Center](docs/screenshots/control-center.png) |
| ![Overview](docs/screenshots/overview.png) | |

## Requirements

- 64-bit PC (x86_64), 1 GB RAM or more
- About 8 GB free disk space to install
- A USB stick to write the ISO to

## Install

There is no live mode. Ishu OS installs to your disk.

1. Download the ISO and write it to a USB stick (for example with Ventoy,
   Rufus or balenaEtcher).
2. Restart the PC and boot from the USB stick.
3. The Ishu OS installer opens. Choose a disk.
4. Choose **Erase disk and install** for a clean install, or install
   alongside an existing system.
5. Set your name and password, then press **Install Ishu OS**.
6. Restart, remove the USB stick, and log in.

> **Back up your files first.** Erasing a disk deletes everything on it.
> The alongside (dual-boot) option has safety checks but has only been
> disk-tested in erase mode, so a backup matters.

## Build from source

The repository contains the Ishu shell source, asset generators, the
system overlay (icons, wallpapers, configs, helper scripts) and build
scripts.

```sh
# On a Debian 13 machine, as root, with debootstrap, squashfs-tools,
# xorriso and grub tools installed:
cd build
./build.sh        # packages + shell compile + trim
./make-iso2.sh    # assemble the hybrid BIOS/UEFI ISO into dist/
```

The build creates a local `rootfs/` and `dist/`; neither is in git.
Expect the first build to download several hundred MB of Debian packages.

## Status and honest limits

- Version 1.0. Tested booting and installing in a 1 GB virtual machine;
  the installer was verified on a blank virtual disk (BIOS and UEFI
  Secure Boot). Real-hardware testing is still ongoing — reports welcome.
- Idle memory measured at about 290 MB in a 1 GB machine.
- NVIDIA's proprietary driver and the Steam client install from Ishu Store
  (they are too large to bundle under the 500 MB ISO limit).
- Some online games with strict anti-cheat do not run on Linux at all.
- Snap packages are not supported, by design.

## License

Ishu OS code and artwork in this repository are licensed under the
**GNU General Public License v3.0** (see [LICENSE](LICENSE)).
The ISO also contains Debian packages, the Linux kernel and other
open-source components, each under its own license; their copyright
notices ship inside the system under `/usr/share/doc/`.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). Bug reports with your PC model,
RAM and what happened are the most useful thing you can send.
