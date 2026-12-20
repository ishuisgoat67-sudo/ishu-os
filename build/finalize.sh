#!/bin/bash
# Ishu OS finalize: overlay, user, services, trim, initrd, ISO
set -e
cd "$(dirname "$0")"
ROOT=rootfs
export DEBIAN_FRONTEND=noninteractive
chroot_run() { chroot "$ROOT" /bin/bash -c "$1"; }
setup_chroot() {
  mount --bind /dev "$ROOT/dev" 2>/dev/null || true
  mount -t proc proc "$ROOT/proc" 2>/dev/null || true
  mount -t sysfs sys "$ROOT/sys" 2>/dev/null || true
}
teardown_chroot() { umount "$ROOT/dev" "$ROOT/proc" "$ROOT/sys" 2>/dev/null || true; }

echo "== overlay =="
cp -a overlay/. "$ROOT/"
# icon theme app icons (symlink into Ishu-Icons)
mkdir -p "$ROOT/usr/share/icons/Ishu-Icons/apps" "$ROOT/usr/share/icons/Ishu-Icons/places" "$ROOT/usr/share/icons/Ishu-Icons/mimetypes"
for i in files apps store notes terminal settings trash logo; do
  cp "$ROOT/usr/share/ishu/icons/$i.svg" "$ROOT/usr/share/icons/Ishu-Icons/apps/ishu-$i.svg" 2>/dev/null || true
done
cp "$ROOT/usr/share/ishu/icons/files.svg" "$ROOT/usr/share/icons/Ishu-Icons/places/folder.svg"
cp "$ROOT/usr/share/ishu/icons/notes.svg" "$ROOT/usr/share/icons/Ishu-Icons/mimetypes/text-x-generic.svg"
cp "$ROOT/usr/share/ishu/icons/apps.svg" "$ROOT/usr/share/icons/Ishu-Icons/mimetypes/application-x-executable.svg"

echo "== scrub upstream desktop entries =="
# keep only Ishu entries; remove any other visible app entries
find "$ROOT/usr/share/applications" -name '*.desktop' ! -name 'ishu-*.desktop' -delete
ls "$ROOT/usr/share/applications"

setup_chroot
echo "== user + services =="
chroot_run "
  id ishu >/dev/null 2>&1 || groupadd -f netdev; useradd -m -s /bin/bash -G sudo,audio,video,netdev,input ishu
  passwd -d ishu
  cp -a /etc/skel/. /home/ishu/ 2>/dev/null || true
  chown -R ishu:ishu /home/ishu
  mkdir -p /etc/sudoers.d
  echo 'ishu ALL=(ALL) NOPASSWD: ALL' > /etc/sudoers.d/ishu-live
  chmod 440 /etc/sudoers.d/ishu-live
  systemctl enable systemd-networkd systemd-resolved iwd ishu-zram ishu-audit 2>/dev/null || true
  systemctl mask avahi-daemon cups ModemManager exim4 bluetooth 2>/dev/null || true
  systemctl set-default multi-user.target
  rm -f /etc/resolv.conf; ln -s /run/systemd/resolve/stub-resolv.conf /etc/resolv.conf
  # autologin on tty1
  mkdir -p /etc/systemd/system/getty@tty1.service.d
  printf '[Service]\nExecStart=\nExecStart=-/sbin/agetty --autologin ishu --noclear %%I \$TERM\n' > /etc/systemd/system/getty@tty1.service.d/autologin.conf
  # flatpak remote if present
  if command -v flatpak >/dev/null; then flatpak remote-add --system --if-not-exists flathub https://flathub.org/repo/flathub.flatpakrepo || true; fi
  # font cache
  fc-cache -f >/dev/null 2>&1 || true
  ldconfig
"
teardown_chroot

echo "== kernel module trim =="
KVER=$(ls "$ROOT/lib/modules" | head -1)
echo "kernel $KVER"
MOD="$ROOT/lib/modules/$KVER/kernel"
du -sh "$MOD" || true
# remove heavy/obscure trees, keep desktop hardware
for d in drivers/infiniband drivers/staging drivers/isdn drivers/media drivers/net/wan \
         drivers/net/wwan drivers/scsi/qla2xxx drivers/scsi/lpfc drivers/scsi/bfa \
         drivers/gpu/drm/nouveau drivers/gpu/drm/radeon drivers/gpu/drm/amd/amdgpu \
         net/sched net/netfilter drivers/target drivers/md drivers/block/drbd \
         sound/soc drivers/usb/gadget drivers/iio drivers/hwmon drivers/leds \
         drivers/watchdog drivers/rtc drivers/mtd drivers/spi drivers/i2c/busses \
         fs/xfs fs/btrfs fs/nfs fs/nfsd fs/ceph fs/cifs fs/ocfs2 fs/gfs2 fs/jfs fs/reiserfs \
         drivers/net/ethernet/mellanox drivers/net/ethernet/chelsio drivers/net/ethernet/netronome \
         drivers/net/ethernet/broadcom/bnxt drivers/net/ethernet/intel/ice drivers/net/ethernet/intel/i40e \
         drivers/net/ethernet/intel/ixgbe drivers/net/wireless/ath/ath11k drivers/net/wireless/mediatek; do
  rm -rf "$MOD/$d"
done
# keep amdgpu? removed above for size; simpledrm/fbdev covers basic display. i915 kept.
chroot_run "depmod $KVER" 2>/dev/null || depmod -b "$ROOT" "$KVER" || true
du -sh "$MOD" || true

echo "== trim =="
rm -rf "$ROOT/var/cache/apt/archives/"*.deb "$ROOT/var/lib/apt/lists/"* \
       "$ROOT/usr/share/man" "$ROOT/usr/share/info" "$ROOT/usr/share/lintian" \
       "$ROOT/usr/share/gtk-doc" "$ROOT/usr/share/help" "$ROOT/tmp/"* "$ROOT/var/tmp/"*
# docs: keep copyright only
find "$ROOT/usr/share/doc" -type f ! -name 'copyright' -delete 2>/dev/null || true
find "$ROOT/usr/share/doc" -type d -empty -delete 2>/dev/null || true
# locales: keep en
find "$ROOT/usr/share/locale" -mindepth 1 -maxdepth 1 -type d ! -name 'en*' ! -name 'C*' -exec rm -rf {} + 2>/dev/null || true
# zoneinfo trim: keep UTC + common
find "$ROOT/usr/share/zoneinfo" -type f ! -name 'UTC' ! -path '*/Asia/*' ! -path '*/Europe/*' ! -path '*/America/*' -delete 2>/dev/null || true
# fonts: drop serif
rm -f "$ROOT/usr/share/fonts/truetype/dejavu/DejaVuSerif"* "$ROOT/usr/share/fonts/truetype/dejavu/DejaVuSansCondensed"* "$ROOT/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold"* 2>/dev/null || true
find "$ROOT/usr" -name '__pycache__' -type d -exec rm -rf {} + 2>/dev/null || true
# icon caches / large icon sizes in hicolor
rm -rf "$ROOT/usr/share/icons/hicolor/512x512" "$ROOT/usr/share/icons/hicolor/256x256" "$ROOT/usr/share/icons/hicolor/192x192" 2>/dev/null || true
# grub themes / locale bloat in rootfs (installer needs modules only)
rm -rf "$ROOT/usr/share/locale"/*/LC_MESSAGES/grub.mo 2>/dev/null || true
# upstream window themes out, Ishu only
find "$ROOT/usr/share/themes" -mindepth 1 -maxdepth 1 ! -name Ishu -exec rm -rf {} +
rm -f "$ROOT/usr/share/applications/mimeinfo.cache"
# font trim: keep Inter regular/medium/semibold/bold + DejaVu Sans/Mono
find "$ROOT/usr/share/fonts" -iname '*Inter*' ! -iname '*Regular*' ! -iname '*Medium*' ! -iname '*SemiBold*' ! -iname '*Bold*' -delete 2>/dev/null || true
find "$ROOT/usr/share/fonts" -iname '*Italic*' -delete 2>/dev/null || true
rm -rf "$ROOT/usr/share/fonts/X11" "$ROOT/usr/share/fonts/cMap" "$ROOT/usr/share/fonts/cmap" 2>/dev/null || true
# kernel build artifacts not needed in live image (installer regenerates initrd)
rm -f "$ROOT/boot/initrd.img-"* "$ROOT/boot/System.map-"* "$ROOT/boot/config-"* "$ROOT/initrd.img" "$ROOT/vmlinuz"
# extra icon aliases for file manager
for n in user-home user-desktop folder-documents folder-download folder-pictures folder-music folder-videos; do
  cp "$ROOT/usr/share/ishu/icons/files.svg" "$ROOT/usr/share/icons/Ishu-Icons/places/$n.svg"
done
for n in text-plain application-pdf image-x-generic audio-x-generic video-x-generic application-x-archive inode-directory; do
  cp "$ROOT/usr/share/ishu/icons/notes.svg" "$ROOT/usr/share/icons/Ishu-Icons/mimetypes/$n.svg"
done
cp "$ROOT/usr/share/ishu/icons/trash.svg" "$ROOT/usr/share/icons/Ishu-Icons/places/user-trash.svg"
# resolv.conf will be symlink; remove build copy first in chroot step already handled
du -sh "$ROOT" --exclude="$ROOT/proc" --exclude="$ROOT/sys" --exclude="$ROOT/dev" 2>/dev/null || du -sh "$ROOT"
echo "finalize-rootfs done"
