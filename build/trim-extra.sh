#!/bin/bash
# Size trim for the <500,000,000-byte ISO budget.
#
# KEEP (do not re-add to the delete lists; Steam/Intel HD-UHD need them):
#   - Mesa DRI drivers: usr/lib/{x86_64,i386}-linux-gnu/dri/{iris,crocus,
#     i915,swrast,kms_swrast,virtio_gpu,zink}_dri.so -> libdril_dri.so,
#     backed by libgallium-*.so in both architectures
#   - ANV Vulkan: libvulkan_intel.so + libvulkan_intel_hasvk.so (amd64),
#     libvulkan_intel.so (i386), libvulkan_virtio.so, the Vulkan loader
#     libvulkan.so.1* (both arch) and usr/share/vulkan/icd.d/intel*.json
#   - libLLVM.so.* (both arch): libgallium/radeonsi/swrast link against it
#   - libz3.so.* (both arch): libLLVM19 depends on it; removing it breaks Mesa
#   - Intel VA-API: dri/iHD_drv_video.so, dri/i965_drv_video.so
#   - ufw/iptables and kernel net/netfilter modules (see finalize.sh)
# What goes instead: non-Intel Vulkan drivers (radeon/nouveau/lvp/
# gfxstream, ~52 MB raw amd64 + ~45 MB i386) together with their ICD
# jsons, so the loader never points at a missing driver.
set -eu
cd "$(dirname "$0")"
ROOT=rootfs
[ -d "$ROOT/usr/lib" ] || { echo "rootfs/ not found; run ./build.sh packages first." >&2; exit 1; }

for libdir in "$ROOT/usr/lib/x86_64-linux-gnu" "$ROOT/usr/lib/i386-linux-gnu"; do
  [ -d "$libdir" ] || continue
  rm -f "$libdir"/libvulkan_radeon.so "$libdir"/libvulkan_nouveau.so \
        "$libdir"/libvulkan_lvp.so "$libdir"/libvulkan_gfxstream.so \
        "$libdir"/libVkLayer_*.so
  # non-Intel VA drivers (symlinks into libgallium; Intel iHD/i965 stay)
  rm -f "$libdir/dri/nouveau_drv_video.so" "$libdir/dri/r600_drv_video.so" \
        "$libdir/dri/radeonsi_drv_video.so"
done
# ICD manifests for drivers removed above (dangling ICDs break vulkaninfo
# and some games); intel / intel_hasvk / virtio manifests stay
rm -f "$ROOT/usr/share/vulkan/icd.d/radeon_icd.json" \
      "$ROOT/usr/share/vulkan/icd.d/nouveau_icd.json" \
      "$ROOT/usr/share/vulkan/icd.d/lvp_icd.json" \
      "$ROOT/usr/share/vulkan/icd.d/gfxstream_vk_icd.json"
rm -rf "$ROOT/usr/share/vulkan/explicit_layer.d" \
       "$ROOT/usr/share/vulkan/implicit_layer.d"

# large optional libraries whose packages are hard deps of something else
# NOTE: libz3.so* must NOT be removed: libLLVM19 (Mesa) depends on it.
# NOTE: libgs.so* must NOT be removed: ghostscript/CUPS depend on it.
# NOTE: libflite_cmu_us_* must NOT be removed: mpv links them directly.
# Qualcomm WCN3990 is an ARM SoC Wi-Fi chip, not x86 PC hardware
rm -rf "$ROOT/usr/lib/firmware/ath10k/WCN3990"
rm -rf "$ROOT/usr/share/poppler" \
       "$ROOT/usr/share/fonts/opentype/urw-base35" \
       "$ROOT/usr/share/ghostscript"
# Qualcomm QCA4019 is a router SoC Wi-Fi chip, not x86 PC hardware
rm -rf "$ROOT/usr/lib/firmware/ath10k/QCA4019"
# CUPS translations/templates: keep English only (like other locales)
find "$ROOT/usr/share/cups/locale" -mindepth 1 -maxdepth 1 -type d ! -name 'en*' -exec rm -rf {} + 2>/dev/null || true
find "$ROOT/usr/share/cups/templates" -mindepth 1 -maxdepth 1 -type d ! -name 'en*' -exec rm -rf {} + 2>/dev/null || true
rm -rf "$ROOT/usr/share/cups/doc-root"
# Emoji font: subset to common ranges (939 of 1501 glyphs, ~7 MB saved
# compressed) so restored libz3/libgs/flite fit the 500 MB budget.
# Needs python3-fonttools on the build host; without it the full font
# stays and the ISO stage will report over-limit.
EMOJI="$ROOT/usr/share/fonts/truetype/noto/NotoColorEmoji.ttf"
if [ -f "$EMOJI" ] && python3 -c 'import fontTools' 2>/dev/null; then
  python3 -m fontTools.subset "$EMOJI" --output-file="$EMOJI.sub" \
    --unicodes="U+2600-27BF,U+1F300-1F64F,U+1F680-1F6FF" 2>/dev/null \
    && mv "$EMOJI.sub" "$EMOJI" || rm -f "$EMOJI.sub"
fi
# build leftovers
rm -rf "$ROOT/usr/lib/gcc" "$ROOT/usr/libexec/gcc" \
       "$ROOT"/usr/bin/*gcc* "$ROOT"/usr/bin/*g++* "$ROOT"/usr/bin/cpp* \
       "$ROOT"/usr/bin/x86_64-linux-gnu-* \
       "$ROOT"/usr/lib/x86_64-linux-gnu/libctf* \
       "$ROOT"/usr/lib/x86_64-linux-gnu/libgprofng* \
       "$ROOT"/usr/lib/x86_64-linux-gnu/libopcodes* \
       "$ROOT"/usr/lib/x86_64-linux-gnu/libbfd*
# perl full modules (perl-base remains for system scripts)
rm -rf "$ROOT"/usr/share/perl/5.40* "$ROOT"/usr/lib/x86_64-linux-gnu/perl/5.40*
# python test/idle/lib2to3
rm -rf "$ROOT/usr/lib/python3.13/test" "$ROOT/usr/lib/python3.13/idlelib" \
       "$ROOT/usr/lib/python3.13/lib2to3" "$ROOT/usr/lib/python3.13/turtledemo" \
       "$ROOT/usr/lib/python3.13/ensurepip"
# udev hwdb sources (compiled hwdb.bin kept if present)
rm -rf "$ROOT/usr/lib/udev/hwdb.d"
# grub: keep pc + efi modules, drop fonts/locales/themes
rm -rf "$ROOT/usr/share/grub/themes" "$ROOT/usr/share/grub/fonts"
find "$ROOT/usr/lib/grub" -name '*.mod' -path '*arm*' -delete 2>/dev/null || true

# sanity: the Intel stack must still be there after trimming
for f in usr/lib/x86_64-linux-gnu/dri/iris_dri.so \
         usr/lib/x86_64-linux-gnu/dri/crocus_dri.so \
         usr/lib/i386-linux-gnu/dri/iris_dri.so \
         usr/lib/x86_64-linux-gnu/libvulkan_intel.so \
         usr/lib/i386-linux-gnu/libvulkan_intel.so \
         usr/lib/x86_64-linux-gnu/libvulkan.so.1 \
         usr/lib/i386-linux-gnu/libvulkan.so.1 \
         usr/share/vulkan/icd.d/intel_icd.json \
         usr/lib/x86_64-linux-gnu/libz3.so.4 \
         usr/lib/i386-linux-gnu/libz3.so.4 \
         usr/lib/x86_64-linux-gnu/libLLVM.so.19.1 \
         usr/sbin/ufw; do
  [ -e "$ROOT/$f" ] || echo "WARNING: $f missing after trim" >&2
done
du -sh "$ROOT" --exclude="$ROOT/proc" --exclude="$ROOT/sys" --exclude="$ROOT/dev" 2>/dev/null || true
