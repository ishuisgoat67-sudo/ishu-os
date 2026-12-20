#!/bin/bash
# Ishu OS build: stage 2 (packages) + stage 3 (trim, squash, ISO)
set -e
cd "$(dirname "$0")"
ROOT=rootfs
export DEBIAN_FRONTEND=noninteractive

chroot_run() { chroot "$ROOT" /bin/bash -c "$1"; }

setup_chroot() {
  cp /etc/resolv.conf "$ROOT/etc/resolv.conf" 2>/dev/null || echo "nameserver 1.1.1.1" > "$ROOT/etc/resolv.conf"
  mount --bind /dev "$ROOT/dev" 2>/dev/null || true
  mount --bind /dev/pts "$ROOT/dev/pts" 2>/dev/null || true
  mount -t proc proc "$ROOT/proc" 2>/dev/null || true
  mount -t sysfs sys "$ROOT/sys" 2>/dev/null || true
}
teardown_chroot() {
  umount "$ROOT/dev/pts" "$ROOT/dev" "$ROOT/proc" "$ROOT/sys" 2>/dev/null || true
}

stage_packages() {
  setup_chroot
  # apt sources + no-recommends before install
  mkdir -p "$ROOT/etc/apt/sources.list.d" "$ROOT/etc/apt/apt.conf.d"
  cp overlay/etc/apt/sources.list.d/ishu.sources "$ROOT/etc/apt/sources.list.d/"
  cp overlay/etc/apt/apt.conf.d/99-ishu "$ROOT/etc/apt/apt.conf.d/"
  rm -f "$ROOT/etc/apt/sources.list"
  chroot_run "apt-get update -qq -o Acquire::Retries=3 -o Acquire::http::Timeout=25 -o Acquire::https::Timeout=25 -o Acquire::Queue-Mode=access"
  # keyring for signed sources
  chroot_run "apt-get install -y -qq --no-install-recommends debian-archive-keyring ca-certificates"
  chroot_run "apt-get update -qq -o Acquire::Retries=3 -o Acquire::http::Timeout=25 -o Acquire::https::Timeout=25 -o Acquire::Queue-Mode=access"
  PKGS="systemd systemd-sysv systemd-resolved dbus udev kmod busybox-static sudo adduser curl tzdata initramfs-tools linux-image-amd64 firmware-linux-free xserver-xorg-core xinit x11-xserver-utils xserver-xorg-input-libinput xserver-xorg-video-fbdev xserver-xorg-video-vesa openbox picom libqt6widgets6 libqt6svg6 pcmanfm-qt qterminal featherpad hicolor-icon-theme iwd alsa-utils grub-efi-amd64-bin grub-pc-bin grub-common efibootmgr dosfstools e2fsprogs squashfs-tools rsync fonts-inter fonts-dejavu-core xdg-utils"
  echo "== install size simulation =="
  chroot_run "apt-get install -y --no-install-recommends --print-uris $PKGS" | grep -c "^'" || true
  chroot_run "apt-get install -y -qq --no-install-recommends -o Acquire::Retries=3 -o Acquire::http::Timeout=25 -o Acquire::https::Timeout=25 -o Acquire::Queue-Mode=access $PKGS"
  echo "== flatpak (optional, size-checked) =="
  chroot_run "apt-get install -y --no-install-recommends --simulate flatpak | tail -2" || true
  chroot_run "apt-get install -y -qq --no-install-recommends flatpak" || echo "flatpak skipped"
  du -sh "$ROOT"
  teardown_chroot
}

stage_shell() {
  setup_chroot
  mkdir -p "$ROOT/root/build"
  cp src/ishu-shell.cpp "$ROOT/root/build/"
  chroot_run "apt-get install -y -qq --no-install-recommends g++ qt6-base-dev libx11-dev libpam0g-dev"
  chroot_run "cd /root/build && g++ -Os -fPIC ishu-shell.cpp -o /usr/local/bin/ishu-shell \$(pkg-config --cflags --libs Qt6Widgets Qt6Gui Qt6Core) -lX11 -lpam && strip /usr/local/bin/ishu-shell && ls -la /usr/local/bin/ishu-shell"
  chroot_run "apt-get purge -y -qq g++ qt6-base-dev libx11-dev libpam0g-dev && apt-get autoremove -y -qq --purge"
  rm -rf "$ROOT/root/build"
  teardown_chroot
}

case "$1" in
  packages) stage_packages ;;
  shell) stage_shell ;;
  *) echo "usage: $0 packages|shell|..." ;;
esac
