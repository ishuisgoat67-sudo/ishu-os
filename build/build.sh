#!/bin/bash
# Ishu OS build driver.
#
#   ./build.sh            full build: rootfs (if missing) -> packages ->
#                         shell -> finalize -> trim -> ISO   (default)
#   ./build.sh all        same as no argument
#   ./build.sh rootfs     debootstrap a fresh rootfs/ (skipped if present)
#   ./build.sh packages   install the package set into rootfs/
#   ./build.sh shell      compile src/ishu-shell.cpp into rootfs/
#   ./build.sh finalize   overlay + live user + services + kernel trim
#   ./build.sh trim       size trim (keeps Intel DRI/Vulkan + firewall)
#   ./build.sh iso        squashfs + hybrid BIOS/UEFI ISO (make-iso2.sh)
#   ./build.sh help       this text
#
# Host dependencies (Debian/Ubuntu names): debootstrap, squashfs-tools
# (mksquashfs), xorriso, dosfstools (mkfs.vfat), mtools (mmd/mcopy),
# grub-pc-bin (grub-mkimage; falls back to the copy inside rootfs/),
# kmod (depmod), xz-utils, zstd, rsync, util-linux, e2fsprogs.
# Must run as root (chroot + bind mounts). See README-BUILD.md.
set -eu
cd "$(dirname "$0")"
ROOT=rootfs
export DEBIAN_FRONTEND=noninteractive
ISHU_VERSION="${ISHU_VERSION:-1.3.1}"; export ISHU_VERSION

usage() { awk 'NR>1 && /^set -eu/{exit} NR>1{sub(/^# ?/,""); print}' "$0"; }

check_host_deps() {
  missing=""
  for c in debootstrap mksquashfs xorriso mkfs.vfat mmd mcopy depmod xz rsync; do
    command -v "$c" >/dev/null 2>&1 || missing="$missing $c"
  done
  if [ -n "$missing" ]; then
    echo "Missing host tools:$missing" >&2
    echo "Install: sudo apt install debootstrap squashfs-tools xorriso dosfstools mtools grub-pc-bin kmod xz-utils zstd rsync" >&2
    echo "(Continuing; the stage that needs a missing tool will fail with its own message.)" >&2
  fi
  [ "$(id -u)" -eq 0 ] || echo "Warning: not running as root; chroot/mount stages will fail." >&2
}

# chroot with argv, never a shell string built from variables
chroot_apt() { chroot "$ROOT" apt-get "$@"; }
APT_OPTS=(-o Acquire::Retries=3 -o Acquire::http::Timeout=25
          -o Acquire::https::Timeout=25 -o Acquire::Queue-Mode=access)

setup_chroot() {
  rm -f "$ROOT/etc/resolv.conf"
  cp /etc/resolv.conf "$ROOT/etc/resolv.conf" 2>/dev/null \
    || echo "nameserver 1.1.1.1" > "$ROOT/etc/resolv.conf"
  mount --bind /dev "$ROOT/dev" 2>/dev/null || true
  mount --bind /dev/pts "$ROOT/dev/pts" 2>/dev/null || true
  mount -t proc proc "$ROOT/proc" 2>/dev/null || true
  mount -t sysfs sys "$ROOT/sys" 2>/dev/null || true
}
teardown_chroot() {
  umount "$ROOT/dev/pts" "$ROOT/dev" "$ROOT/proc" "$ROOT/sys" 2>/dev/null || true
}

stage_rootfs() {
  if [ -f "$ROOT/etc/os-release" ] || [ -f "$ROOT/usr/lib/os-release" ]; then
    echo "rootfs/ already exists; skipping debootstrap (delete it to rebuild from scratch)."
    return
  fi
  command -v debootstrap >/dev/null 2>&1 || { echo "debootstrap not installed on host." >&2; exit 1; }
  debootstrap --arch=amd64 --variant=minbase \
    --include=debian-archive-keyring,ca-certificates \
    trixie "$ROOT" http://deb.debian.org/debian
}

stage_packages() {
  setup_chroot
  trap teardown_chroot EXIT
  mkdir -p "$ROOT/etc/apt/sources.list.d" "$ROOT/etc/apt/apt.conf.d"
  cp overlay/etc/apt/sources.list.d/ishu.sources "$ROOT/etc/apt/sources.list.d/"
  cp overlay/etc/apt/apt.conf.d/99-ishu "$ROOT/etc/apt/apt.conf.d/"
  rm -f "$ROOT/etc/apt/sources.list"
  chroot_apt update -qq "${APT_OPTS[@]}"
  chroot_apt install -y -qq --no-install-recommends debian-archive-keyring ca-certificates
  chroot_apt update -qq "${APT_OPTS[@]}"
  # i386 for Steam / 32-bit games (Mesa + Vulkan loader below)
  chroot "$ROOT" dpkg --add-architecture i386
  chroot_apt update -qq "${APT_OPTS[@]}"
  # PKGS is the curated top-level source of truth for a fresh build;
  # packages-manifest.txt is the record of the shipped rootfs (exact
  # name:arch=version, 792 packages + xinput). Every top-level package in
  # the manifest must appear here (apt resolves libraries/deps); if you
  # add a package to rootfs by hand, add it here AND regenerate the
  # manifest, or a fresh build will silently differ from the shipped ISO.
  # NOTE: pcmanfm-qt/featherpad were removed -- they are not in the
  # shipped rootfs/manifest (Ishu Files/Notes are in ishu-shell).
  PKGS=(
    systemd systemd-sysv systemd-resolved dbus udev kmod busybox-static sudo
    adduser curl tzdata initramfs-tools linux-image-amd64
    # firmware (Wi-Fi/Bluetooth/audio/GPU for real laptops)
    firmware-linux-free firmware-intel-graphics firmware-amd-graphics
    firmware-atheros firmware-brcm80211 firmware-iwlwifi
    firmware-misc-nonfree firmware-realtek firmware-sof-signed
    xserver-xorg-core xinit x11-xserver-utils x11-xkb-utils xinput
    xserver-xorg-input-libinput
    xserver-xorg-video-fbdev xserver-xorg-video-vesa
    xserver-xorg-video-intel xserver-xorg-video-amdgpu
    xserver-xorg-video-nouveau
    openbox picom
    libqt6widgets6 libqt6svg6 qterminal
    hicolor-icon-theme iwd iw rfkill alsa-utils
    pipewire pipewire-alsa pipewire-pulse wireplumber
    gstreamer1.0-plugins-base gstreamer1.0-plugins-good
    gstreamer1.0-libav gstreamer1.0-pipewire
    grub-efi-amd64-bin grub-efi-amd64-signed grub-pc-bin grub-common
    shim-signed efibootmgr dosfstools e2fsprogs squashfs-tools rsync
    fonts-inter fonts-dejavu-core fonts-dejavu-mono fonts-nafees
    fonts-noto-core fonts-noto-mono fonts-noto-color-emoji
    xdg-utils os-prober parted fdisk
    # hardware / power / printing / media / gaming (in shipped rootfs)
    bluez tlp upower pciutils usbutils dmidecode hdparm vainfo
    cups avahi-daemon ipp-usb sane-utils
    mpv gamemode mangohud steam-devices
    openvpn wireguard-tools cifs-utils nfs-common
    7zip zip unzip poppler-utils flatpak
    # firewall: ufw + iptables (kernel netfilter modules are kept by
    # finalize.sh; do not trim net/netfilter or ufw cannot load rules)
    ufw iptables
    # Intel graphics: DRI (iris/crocus/i915 via mesa-libgallium), ANV
    # Vulkan + loader, VA-API. trim-extra.sh must keep these.
    libgl1-mesa-dri libegl-mesa0 libglx-mesa0 mesa-vulkan-drivers
    libvulkan1 mesa-va-drivers intel-media-va-driver i965-va-driver
    libgl1-mesa-dri:i386 libegl-mesa0:i386 libglx-mesa0:i386
    mesa-vulkan-drivers:i386 libvulkan1:i386
  )
  echo "== install size simulation =="
  chroot_apt install -y --no-install-recommends --simulate "${PKGS[@]}" | tail -2 || true
  chroot_apt install -y -qq --no-install-recommends "${APT_OPTS[@]}" "${PKGS[@]}"
  # flatpak is part of PKGS above (the shipped rootfs has it, with the
  # Flathub remote added by finalize.sh with GPG verification on).
  du -sh "$ROOT"
  teardown_chroot
  trap - EXIT
}

stage_shell() {
  setup_chroot
  trap teardown_chroot EXIT
  mkdir -p "$ROOT/root/build"
  cp src/ishu-shell.cpp "$ROOT/root/build/"
  chroot_apt update -qq
  chroot_apt install -y -qq --no-install-recommends g++ qt6-base-dev libx11-dev libpam0g-dev
  chroot "$ROOT" /bin/bash -c '
    cd /root/build &&
    g++ -Os -fPIC ishu-shell.cpp -o /usr/local/bin/ishu-shell \
      $(pkg-config --cflags --libs Qt6Widgets Qt6Gui Qt6Core) -lX11 -lpam &&
    strip /usr/local/bin/ishu-shell && ls -la /usr/local/bin/ishu-shell'
  chroot_apt purge -y -qq g++ qt6-base-dev libx11-dev libpam0g-dev
  chroot_apt autoremove -y -qq --purge
  rm -rf "$ROOT/root/build"
  teardown_chroot
  trap - EXIT
}

stage_all() {
  stage_rootfs
  stage_packages
  stage_shell
  ./finalize.sh
  ./trim-extra.sh
  ./make-iso2.sh
}

case "${1:-all}" in
  all)      check_host_deps; stage_all ;;
  rootfs)   check_host_deps; stage_rootfs ;;
  packages) stage_packages ;;
  shell)    stage_shell ;;
  finalize) ./finalize.sh ;;
  trim)     ./trim-extra.sh ;;
  iso)      check_host_deps; ./make-iso2.sh ;;
  help|-h|--help) usage ;;
  *) echo "Unknown stage: $1" >&2; usage >&2; exit 2 ;;
esac
