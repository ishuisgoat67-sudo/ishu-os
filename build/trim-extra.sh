#!/bin/bash
# Manual size trim: large optional libraries whose packages are hard deps.
# Desktop uses software rendering; GPU accel libraries omitted for <500MB.
set -e; cd "$(dirname "$0")"; ROOT=rootfs
rm -f $ROOT/usr/lib/x86_64-linux-gnu/libLLVM.so* $ROOT/usr/lib/x86_64-linux-gnu/libgallium*.so \
      $ROOT/usr/lib/x86_64-linux-gnu/libvulkan.so* $ROOT/usr/lib/x86_64-linux-gnu/libgs.so* \
      $ROOT/usr/lib/x86_64-linux-gnu/libz3.so*
rm -rf $ROOT/usr/lib/x86_64-linux-gnu/dri $ROOT/usr/share/vulkan $ROOT/usr/share/poppler \
       $ROOT/usr/share/fonts/opentype/urw-base35 $ROOT/usr/share/ghostscript
# build leftovers
rm -rf $ROOT/usr/lib/gcc $ROOT/usr/libexec/gcc $ROOT/usr/bin/*gcc* $ROOT/usr/bin/*g++* $ROOT/usr/bin/cpp* \
       $ROOT/usr/bin/x86_64-linux-gnu-* $ROOT/usr/lib/x86_64-linux-gnu/libctf* $ROOT/usr/lib/x86_64-linux-gnu/libgprofng* \
       $ROOT/usr/lib/x86_64-linux-gnu/libopcodes* $ROOT/usr/lib/x86_64-linux-gnu/libbfd*
# perl full modules (perl-base remains for system scripts)
rm -rf $ROOT/usr/share/perl/5.40* $ROOT/usr/lib/x86_64-linux-gnu/perl/5.40*
# python test/idle/lib2to3
rm -rf $ROOT/usr/lib/python3.13/test $ROOT/usr/lib/python3.13/idlelib $ROOT/usr/lib/python3.13/lib2to3 \
       $ROOT/usr/lib/python3.13/turtledemo $ROOT/usr/lib/python3.13/ensurepip
# udev hwdb sources (compiled hwdb.bin kept if present)
rm -rf $ROOT/usr/lib/udev/hwdb.d
# grub: keep pc + efi modules, drop fonts/locales/themes
rm -rf $ROOT/usr/share/grub/themes $ROOT/usr/share/grub/fonts
find $ROOT/usr/lib/grub -name '*.mod' -path '*arm*' -delete 2>/dev/null || true
du -sh $ROOT --exclude=$ROOT/proc --exclude=$ROOT/sys --exclude=$ROOT/dev 2>/dev/null || true
