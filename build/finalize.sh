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

echo "== stale purge (build-machine junk must never ship) =="
# H5: rootfs accumulates probe screenshots, caches and build leftovers
# between builds. Purge them every finalize so fresh == shipped.
# Reset shipped desktop config to clean Ishu defaults: build/video
# sessions leave preset/wallpaper/slider files in home/ishu/.config that
# the installer copies to the new user (Eleven preset shipped as
# "default" in 1.3). Keep only picom configs + theme.
if [ -d "$ROOT/home/ishu/.config/ishu" ]; then
  find "$ROOT/home/ishu/.config/ishu" -type f \
    ! -name 'picom.conf' ! -name 'picom-lite.conf' ! -name 'theme' -delete
  printf 'dark\n' > "$ROOT/home/ishu/.config/ishu/theme"
fi
rm -rf "$ROOT/home/hatch" "$ROOT/root/build" "$ROOT/home/ishu/.cache" \
       "$ROOT/tmp/"* "$ROOT/var/tmp/"* "$ROOT/var/log/"* \
       "$ROOT/etc/.resolv.conf.systemd-resolved.bak"
rm -f "$ROOT"/*.png
# L4: ishu-audit dumped ps/journal/session logs to serial; it is removed
# from the shipped image entirely (overlay no longer contains it).
rm -f "$ROOT/usr/local/bin/ishu-audit" \
      "$ROOT/etc/systemd/system/ishu-audit.service" \
      "$ROOT/etc/systemd/system/multi-user.target.wants/ishu-audit.service"
# top-level overlay icon copies are not part of the image layout
rm -f "$ROOT/apps.png" "$ROOT/files.png" "$ROOT/logo.png" "$ROOT/logo-dark.png" \
      "$ROOT/notes.png" "$ROOT/settings.png" "$ROOT/store.png" \
      "$ROOT/terminal.png" "$ROOT/trash.png"

echo "== overlay =="
cp -a overlay/. "$ROOT/"
# normalize permissions: overlay dirs must not ship group-only (2770)
# or non-nogroup users (messagebus, the installed account) cannot exec
find "$ROOT/usr" "$ROOT/etc" "$ROOT/lib" -type d -exec chmod 755 {} + 2>/dev/null || true
chmod 755 "$ROOT" "$ROOT/home" 2>/dev/null || true
chmod 700 "$ROOT/root" 2>/dev/null || true
chmod 640 "$ROOT/etc/shadow" "$ROOT/etc/gshadow" 2>/dev/null || true
# L4: shipped scripts are 755 root:root, never group/world-writable
chown root:root "$ROOT"/usr/local/bin/ishu-* 2>/dev/null || true
chmod 755 "$ROOT"/usr/local/bin/ishu-* 2>/dev/null || true
# H5: themes + wallpapers live in overlay/ (copied from rootfs); a fresh
# build must have all four Openbox themes and the theme wallpapers.
for t in Ishu IshuFrutiger IshuSeven IshuEleven; do
  [ -f "$ROOT/usr/share/themes/$t/openbox-3/themerc" ] \
    || { echo "Missing Openbox theme in overlay/rootfs: $t" >&2; exit 1; }
done
for w in wallpaper-frutiger.png wallpaper-seven.png wallpaper-eleven.png; do
  [ -f "$ROOT/usr/share/ishu/$w" ] \
    || { echo "Missing wallpaper in overlay/rootfs: $w" >&2; exit 1; }
done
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
# upstream entries (mpv, qterminal, ...) must not leak into Ishu Apps
if find "$ROOT/usr/share/applications" -name '*.desktop' ! -name 'ishu-*.desktop' | grep -q .; then
  echo "Non-Ishu desktop entries remain after scrub" >&2; exit 1
fi

setup_chroot
echo "== user + services =="
chroot_run "
  groupadd -f netdev; groupadd -f plugdev
  id ishu >/dev/null 2>&1 || useradd -m -s /bin/bash -G sudo,audio,video,netdev,input,plugdev ishu
  # LIVE IMAGE ONLY: empty password + NOPASSWD sudo + autologin below.
  # ishu-installer-backend removes the ishu user (or sets its password if
  # the chosen username is ishu), the sudoers file and autologin on the
  # installed system. Do not rely on these surviving an install.
  passwd -d ishu
  chmod 640 /etc/shadow /etc/gshadow 2>/dev/null || true
  chgrp shadow /etc/shadow /etc/gshadow 2>/dev/null || true
  mkdir -p /etc/ishu; printf 'ishu\n' > /etc/ishu/desktop-user; chmod 644 /etc/ishu/desktop-user
  cp -a /etc/skel/. /home/ishu/ 2>/dev/null || true
  chown -R ishu:ishu /home/ishu
  mkdir -p /etc/sudoers.d
  echo 'ishu ALL=(ALL) NOPASSWD: ALL' > /etc/sudoers.d/ishu-live
  chmod 440 /etc/sudoers.d/ishu-live
  systemctl enable systemd-networkd systemd-resolved iwd ishu-zram ishu-desktop ishu-autoinstall ufw 2>/dev/null || true
  # L1: firewall on by default. /etc/default/ufw already ships
  # DEFAULT_INPUT_POLICY=DROP / DEFAULT_OUTPUT_POLICY=ACCEPT and
  # user.rules only carries the limit chains, so enabling blocks
  # unsolicited incoming traffic without breaking outgoing/DHCP/DNS
  # (before.rules allows loopback, established, DHCP client, mDNS).
  if [ -f /etc/ufw/ufw.conf ]; then
    sed -i 's/^ENABLED=.*/ENABLED=yes/' /etc/ufw/ufw.conf
    grep -q '^ENABLED=yes' /etc/ufw/ufw.conf || echo 'ENABLED=yes' >> /etc/ufw/ufw.conf
  fi
  systemctl mask avahi-daemon ModemManager exim4 2>/dev/null || true
  systemctl set-default multi-user.target
  rm -f /etc/resolv.conf; ln -s /run/systemd/resolve/stub-resolv.conf /etc/resolv.conf
  # H1: NO getty autologin anywhere. The desktop service owns the GUI
  # (installer session on the medium, PAM login gate when installed);
  # getty@tty1 stays masked exactly as in the shipped rootfs. The
  # installer unmasks it on the installed system, where it is a normal
  # password login prompt.
  rm -rf /etc/systemd/system/getty@tty1.service.d
  ln -sf /dev/null /etc/systemd/system/getty@tty1.service
  # H4: Flathub remote WITH GPG verification. The key ships in overlay
  # (usr/share/ishu/flathub.gpg, from https://flathub.org/repo/
  # flathub.flatpakrepo, fingerprint 6E5C 05D9 79C7 6DAF 93C0 8135 4184
  # DD4D 907A 7CAE). Never add the remote without the key: that is how
  # gpg-verify=false ended up in the shipped config.
  if command -v flatpak >/dev/null; then
    flatpak remote-delete --system flathub 2>/dev/null || true
    flatpak remote-add --system --gpg-import=/usr/share/ishu/flathub.gpg flathub https://dl.flathub.org/repo/
  fi
  # font cache
  fc-cache -f >/dev/null 2>&1 || true
  ldconfig
"
teardown_chroot

echo "== kernel module trim =="
KVER=$(ls "$ROOT/lib/modules" | head -1)
printf '%s' "$KVER" | grep -Eq '^[A-Za-z0-9.+_-]+$' || { echo "Bad kernel version: $KVER" >&2; exit 1; }
echo "kernel $KVER"
MOD="$ROOT/lib/modules/$KVER/kernel"
du -sh "$MOD" || true
# remove heavy/obscure trees, keep desktop hardware.
# KEEP net/netfilter + net/ipv4/netfilter + net/ipv6/netfilter: ufw/iptables
# need nf_tables, nft_compat, nft_ct, x_tables, xt_conntrack/xt_addrtype/
# xt_limit/xt_LOG, nf_conntrack, nf_nat, ip_tables/ip6_tables and friends.
# (Top-level net/netfilter is ~1.2 MB of .ko.xz; only ipset/ipvs are cut.)
for d in drivers/infiniband drivers/staging drivers/isdn drivers/media drivers/net/wan \
         drivers/net/wwan drivers/scsi/qla2xxx drivers/scsi/lpfc drivers/scsi/bfa \
         drivers/gpu/drm/nouveau drivers/gpu/drm/radeon drivers/gpu/drm/amd/amdgpu \
         net/sched net/netfilter/ipset net/netfilter/ipvs drivers/target drivers/md drivers/block/drbd \
         sound/soc drivers/usb/gadget drivers/iio drivers/hwmon drivers/leds \
         drivers/watchdog drivers/rtc drivers/mtd drivers/spi drivers/i2c/busses \
         fs/xfs fs/btrfs fs/nfs fs/nfsd fs/ceph fs/cifs fs/ocfs2 fs/gfs2 fs/jfs fs/reiserfs \
         drivers/net/ethernet/mellanox drivers/net/ethernet/chelsio drivers/net/ethernet/netronome \
         drivers/net/ethernet/broadcom/bnxt drivers/net/ethernet/intel/ice drivers/net/ethernet/intel/i40e \
         drivers/net/ethernet/intel/ixgbe drivers/net/wireless/ath/ath11k drivers/net/wireless/mediatek; do
  rm -rf "$MOD/$d"
done
# keep amdgpu? removed above for size; simpledrm/fbdev covers basic display. i915 kept.
depmod -b "$ROOT" "$KVER" || true
du -sh "$MOD" || true

echo "== trim =="
rm -rf "$ROOT/var/cache/apt/archives/"*.deb "$ROOT/var/lib/apt/lists/"* \
       "$ROOT/usr/share/man" "$ROOT/usr/share/info" "$ROOT/usr/share/lintian" \
       "$ROOT/usr/share/gtk-doc" "$ROOT/usr/share/help" "$ROOT/tmp/"* "$ROOT/var/tmp/"*
# docs: keep copyright only. H6: NEVER strip copyright files -- they are
# the licence notices for every shipped package. (An earlier trim left
# only 84 of ~790; they were restored from the .deb cache/downloads.)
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
find "$ROOT/usr/share/themes" -mindepth 1 -maxdepth 1 ! -name 'Ishu*' -exec rm -rf {} +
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

echo "== finalize asserts =="
# H1 login gate + desktop service enabled (fresh build == shipped)
grep -q "ishu-shell login" "$ROOT/usr/local/bin/ishu-xinitrc" \
  || { echo "ASSERT: login gate missing from ishu-xinitrc" >&2; exit 1; }
[ -L "$ROOT/etc/systemd/system/multi-user.target.wants/ishu-desktop.service" ] \
  || { echo "ASSERT: ishu-desktop.service not enabled" >&2; exit 1; }
if grep -Rqs "autologin" "$ROOT/etc/systemd/system/getty@tty1.service.d" 2>/dev/null; then
  echo "ASSERT: getty autologin present" >&2; exit 1
fi
# H2 autoinstall gated, no hard-coded password
grep -q "ConditionKernelCommandLine=ishu.autoinstall.confirm=ERASE" \
  "$ROOT/etc/systemd/system/ishu-autoinstall.service" \
  || { echo "ASSERT: autoinstall not cmdline-gated" >&2; exit 1; }
# L4 audit helper must not ship
[ ! -e "$ROOT/usr/local/bin/ishu-audit" ] \
  || { echo "ASSERT: ishu-audit still in rootfs" >&2; exit 1; }
# L1 firewall on
grep -q "^ENABLED=yes" "$ROOT/etc/ufw/ufw.conf" \
  || { echo "ASSERT: ufw not enabled by default" >&2; exit 1; }
# H4 flatpak GPG verification on
if [ -f "$ROOT/var/lib/flatpak/repo/config" ]; then
  if grep -q "gpg-verify=false" "$ROOT/var/lib/flatpak/repo/config"; then
    echo "ASSERT: flatpak remote has gpg-verify=false" >&2; exit 1
  fi
  ls "$ROOT"/var/lib/flatpak/repo/*trustedkeys.gpg >/dev/null 2>&1 \
    || { echo "ASSERT: flatpak trustedkeys.gpg missing" >&2; exit 1; }
fi
# resolv.conf is the systemd-resolved stub symlink, not a build copy
[ "$(readlink "$ROOT/etc/resolv.conf" 2>/dev/null)" = "/run/systemd/resolve/stub-resolv.conf" ] \
  || { echo "ASSERT: /etc/resolv.conf is not the stub symlink" >&2; exit 1; }
# H6 copyright coverage: at least 85% of unique package names
PKG_NAMES=$(awk '/^Package:/{print $2}' "$ROOT/var/lib/dpkg/status" | sort -u | wc -l)
COPYRIGHTS=$(find "$ROOT/usr/share/doc" -name copyright | wc -l)
echo "copyright files: $COPYRIGHTS for $PKG_NAMES package names"
[ "$COPYRIGHTS" -ge $((PKG_NAMES * 85 / 100)) ] \
  || { echo "ASSERT: copyright coverage too low ($COPYRIGHTS/$PKG_NAMES)" >&2; exit 1; }
echo "finalize-rootfs done"

# PAM lock screen: unix_chkpwd must be setgid shadow or pam_unix cannot verify
chgrp shadow "$ROOT/usr/sbin/unix_chkpwd" 2>/dev/null || true
chmod 2755 "$ROOT/usr/sbin/unix_chkpwd" 2>/dev/null || true
chmod 640 "$ROOT/etc/shadow" "$ROOT/etc/gshadow" 2>/dev/null || true
