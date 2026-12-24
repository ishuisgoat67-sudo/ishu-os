#!/bin/bash
# Ishu OS ISO: initrd + squashfs + BIOS/UEFI (Secure Boot signed shim).
# Host deps: xorriso, squashfs-tools (mksquashfs), dosfstools (mkfs.vfat),
# mtools (mmd/mcopy), kmod (depmod), xz/zstd. grub-mkimage and mkfs.vfat
# fall back to the copies inside rootfs/ (via chroot) when absent on host.
# Output: $ISHU_OUTDIR/Ishu-OS-$ISHU_VERSION-amd64.iso
#   ISHU_VERSION default 1.3.1; ISHU_OUTDIR default ~/workspace/your_files/ishu-os
#   when that exists, else ./out (fresh clone).
set -eu
cd "$(dirname "$0")"
ROOT=rootfs
ISHU_VERSION="${ISHU_VERSION:-1.3.1}"
if [ -z "${ISHU_OUTDIR:-}" ]; then
  if [ -d "$HOME/workspace/your_files" ]; then ISHU_OUTDIR="$HOME/workspace/your_files/ishu-os";
  else ISHU_OUTDIR="$PWD/out"; fi
fi
# local host-tools tree used on the build VM, if present
[ -d tools-host/usr/bin ] && PATH="$PWD/tools-host/usr/bin:$PWD/tools-host/usr/sbin:$PATH"
for c in xorriso mksquashfs mmd mcopy depmod; do
  command -v "$c" >/dev/null 2>&1 || { echo "Missing host tool: $c (apt install xorriso squashfs-tools mtools kmod)" >&2; exit 1; }
done
KVER_CHECK=$(ls "$ROOT/lib/modules" | head -1)
printf '%s' "$KVER_CHECK" | grep -Eq '^[A-Za-z0-9.+_-]+$' || { echo "Bad kernel version: $KVER_CHECK" >&2; exit 1; }
KVER=$(ls "$ROOT/lib/modules" | head -1)
echo "kernel $KVER"
rm -rf iso initrd-tree; mkdir -p iso/boot/grub iso/live initrd-tree
[ "${REUSE_SQUASH:-0}" = 1 ] && [ -f /tmp/filesystem.squashfs ] && cp /tmp/filesystem.squashfs iso/live/filesystem.squashfs
echo "== initrd =="
mkdir -p initrd-tree/{bin,proc,sys,dev,newroot,media}
cp "$ROOT/usr/bin/busybox" initrd-tree/bin/busybox 2>/dev/null || cp "$ROOT/bin/busybox" initrd-tree/bin/busybox
chmod +x initrd-tree/bin/busybox
cat > initrd-tree/init <<'INIT'
#!/bin/busybox sh
/bin/busybox --install -s /bin
mount -t proc proc /proc
mount -t sysfs sys /sys
mount -t devtmpfs dev /dev 2>/dev/null || mdev -s
exec >/dev/console 2>&1
for m in crc32c-intel libcrc32c crc16 mbcache jbd2 ext4 vfat fat nls_cp437 nls_ascii \
  squashfs overlay loop isofs cdrom sr_mod sd_mod scsi_mod libata ahci ata_piix \
  nvme-core nvme virtio virtio_ring virtio_pci virtio_blk virtio_scsi \
  usbcore usb-common xhci-hcd xhci-pci ehci-hcd ehci-pci uhci-hcd ohci-hcd usb-storage \
  hid hid-generic usbhid input-core evdev; do
  modprobe $m 2>/dev/null
done
sleep 1
FOUND=""
for i in 1 2 3 4 5 6 7 8 9 10 15 20; do
  for dev in /dev/sr0 /dev/sr1 /dev/vda /dev/vda1 /dev/sda /dev/sda1 /dev/sdb /dev/sdb1 /dev/nvme0n1 /dev/nvme0n1p1; do
    [ -b "$dev" ] || continue
    if mount -o ro "$dev" /media 2>/dev/null; then
      if [ -f /media/live/filesystem.squashfs ]; then FOUND="$dev"; break 2; fi
      umount /media
    fi
  done
  mdev -s 2>/dev/null; sleep 1
done
if [ -z "$FOUND" ]; then
  # No root shell fallback: a shell here would be unauthenticated root
  # on the console. Halt with a message instead.
  echo "Ishu OS could not find its startup disc."
  echo "Please check the USB drive and restart the computer."
  sync
  while true; do sleep 3600; done
fi
mkdir -p /lower /upper /work
mount -t squashfs -o ro /media/live/filesystem.squashfs /lower
mount -t tmpfs -o size=50%,mode=755 tmpfs /upper
mkdir -p /upper/upper /upper/work
mount -t overlay overlay -o lowerdir=/lower,upperdir=/upper/upper,workdir=/upper/work /newroot
mkdir -p /newroot/media/ishu-live
mount --move /media /newroot/media/ishu-live 2>/dev/null || true
mount --move /proc /newroot/proc 2>/dev/null || true
mount --move /sys /newroot/sys 2>/dev/null || true
mount --move /dev /newroot/dev 2>/dev/null || true
exec switch_root /newroot /sbin/init
INIT
chmod +x initrd-tree/init
mkdir -p "initrd-tree/lib/modules/$KVER"
MODLIST="squashfs overlay loop isofs vfat ext4 sd_mod sr_mod ahci ata_piix nvme virtio_blk virtio_pci virtio_scsi xhci_pci ehci_pci uhci_hcd ohci_hcd usb_storage usbhid hid_generic evdev"
for m in $MODLIST; do
  modprobe -d "$ROOT" -S "$KVER" --show-depends "$m" 2>/dev/null | grep '^insmod' | awk '{print $2}' | while read -r f; do
    rel=${f#$(pwd)/$ROOT}
    dest="initrd-tree${rel%.xz}"; dest="${dest%.zst}"
    mkdir -p "$(dirname "$dest")"
    case "$f" in
      *.xz) xz -dc "$f" > "$dest" ;;
      *.zst) zstd -dc "$f" > "$dest" 2>/dev/null || cp "$f" "$dest" ;;
      *) cp "$f" "$dest" ;;
    esac
  done
done
cp "$ROOT/lib/modules/$KVER/modules.builtin" "initrd-tree/lib/modules/$KVER/" 2>/dev/null || true
depmod -b initrd-tree "$KVER" 2>/dev/null || true
( cd initrd-tree && find . -print0 | ../rootfs/usr/bin/busybox cpio --null -o -H newc 2>/dev/null | gzip -9 ) > iso/boot/initrd.img
cp "$ROOT/boot/vmlinuz-$KVER" iso/boot/vmlinuz
ls -lh iso/boot/
echo "== squashfs =="
if [ "${REUSE_SQUASH:-0}" = 1 ] && [ -f iso/live/filesystem.squashfs ]; then
  echo reusing iso/live/filesystem.squashfs
else
  mksquashfs "$ROOT" iso/live/filesystem.squashfs -comp xz -Xdict-size 100% -b 1M -processors 4 -noappend -quiet -e proc sys dev mnt
fi
ls -lh iso/live/filesystem.squashfs
echo "== grub =="
cp rootfs/usr/share/ishu/boot.png iso/boot/grub/boot.png
cat > iso/boot/grub/grub.cfg <<'GRUB'
set timeout=3
set default=0
insmod all_video
insmod gfxterm
insmod png
set gfxmode=auto
terminal_output gfxterm
background_image /boot/grub/boot.png
set color_normal=white/black
set color_highlight=black/white
menuentry "Install Ishu OS" {
  linux /boot/vmlinuz boot=ishu ishu.installer quiet splash loglevel=0 vt.global_cursor_default=0 console=tty1
  initrd /boot/initrd.img
}
menuentry "Ishu OS Safe Graphics" {
  linux /boot/vmlinuz boot=ishu ishu.installer ishu.safe nomodeset quiet splash loglevel=0 vt.global_cursor_default=0 console=tty1
  initrd /boot/initrd.img
}
GRUB
mkdir -p "$ISHU_OUTDIR"
# BIOS boot files from grub packages. eltorito.img is GENERATED here with
# grub-mkimage (it is not stored in the repo): host grub-mkimage if present,
# otherwise the copy inside rootfs/ via chroot.
mkdir -p iso/boot/grub/i386-pc iso/boot/grub/fonts
ELT_MODULES="biosdisk iso9660 part_gpt part_msdos ext2 fat normal configfile search search_fs_uuid search_label linux echo test ls cat gfxterm png all_video font video_fb vbe vga_text terminal gfxmenu"
# shellcheck disable=SC2086
if command -v grub-mkimage >/dev/null 2>&1; then
  grub-mkimage -O i386-pc-eltorito -d "$ROOT/usr/lib/grub/i386-pc" \
    -o iso/boot/grub/i386-pc/eltorito.img -p /boot/grub $ELT_MODULES
else
  # shellcheck disable=SC2086
  chroot "$ROOT" /usr/bin/grub-mkimage -O i386-pc-eltorito \
    -o /tmp/eltorito.img -p /boot/grub $ELT_MODULES
  mv "$ROOT/tmp/eltorito.img" iso/boot/grub/i386-pc/eltorito.img
fi
[ -s iso/boot/grub/i386-pc/eltorito.img ] || { echo "eltorito.img generation failed" >&2; exit 1; }
cp -a "$ROOT/usr/lib/grub/i386-pc/"*.mod iso/boot/grub/i386-pc/ 2>/dev/null || true
cp "$ROOT/usr/share/grub/unicode.pf2" iso/boot/grub/fonts/ 2>/dev/null || true
echo "== Secure Boot EFI image (signed shim + signed grub) =="
rm -f efi.img
dd if=/dev/zero of=efi.img bs=1M count=5 2>/dev/null
if command -v mkfs.vfat >/dev/null 2>&1; then
  mkfs.vfat -F12 -n ISHU-EFI efi.img >/dev/null
else
  cp efi.img "$ROOT/tmp/efi.img"
  chroot "$ROOT" /usr/sbin/mkfs.vfat -F12 -n ISHU-EFI /tmp/efi.img >/dev/null
  mv "$ROOT/tmp/efi.img" efi.img
fi
mmd -i efi.img ::/EFI ::/EFI/BOOT
mcopy -i efi.img "$ROOT/usr/lib/shim/shimx64.efi.signed" ::/EFI/BOOT/BOOTX64.EFI
mcopy -i efi.img "$ROOT/usr/lib/grub/x86_64-efi-signed/gcdx64.efi.signed" ::/EFI/BOOT/grubx64.efi
mcopy -i efi.img "$ROOT/usr/lib/shim/mmx64.efi.signed" ::/EFI/BOOT/mmx64.efi
cp efi.img iso/efi.img
ISO_OUT="$ISHU_OUTDIR/Ishu-OS-$ISHU_VERSION-amd64.iso"
rm -f "$ISO_OUT"
mkdir -p tmp
TMPDIR=$PWD/tmp xorriso -as mkisofs -iso-level 3 -full-iso9660-filenames -volid ISHU_OS \
  -eltorito-boot boot/grub/i386-pc/eltorito.img -no-emul-boot -boot-load-size 4 -boot-info-table \
  --grub2-boot-info --grub2-mbr "$ROOT/usr/lib/grub/i386-pc/boot_hybrid.img" \
  -eltorito-alt-boot -e efi.img -no-emul-boot -isohybrid-gpt-basdat \
  -append_partition 2 0xef iso/efi.img \
  -o "$ISO_OUT" iso 2>&1 | tail -3
ls -lh "$ISO_OUT"
stat -c%s "$ISO_OUT"
ISO_BYTES=$(stat -c%s "$ISO_OUT")
[ "$ISO_BYTES" -lt 500000000 ] || { echo "ISO is $ISO_BYTES bytes, over the 500000000 limit" >&2; exit 1; }
xorriso -indev "$ISO_OUT" -report_el_torito plain 2>/dev/null | tail -8
