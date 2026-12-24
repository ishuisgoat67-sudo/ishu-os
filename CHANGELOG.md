# Changelog

## 1.3.1 — 2026-12-24
- Patch after second external review: lock/login keyboard grab moved to
  Qt (password typing works), alongside free-space check reads the
  correct sfdisk column, libz3 restored (Mesa/LLVM), kernel updates via
  apt-get upgrade --with-new-pkgs, screen locks before suspend, AMD/
  Nouveau claims corrected (modules not included, basic display only).
- Also restored libgs (ghostscript/CUPS) and flite voice libraries
  (mpv) found missing by a full ldd audit; emoji font subset and
  router-SoC Wi-Fi firmware trimmed to stay under the size limit.
- ISO 497,147,904 bytes. SHA-256
  b62ba513b604b882edcad408d152cf20f5146c8c36c38a2672d34fee4e012b86

## 1.3 — 2026-12-23
- Security fixes after external code review: SSID/filename shell injection
  removed (argv/environment only), PAM-only fail-closed lock and login
  screen, live installer user removed from installed systems (account is
  exactly the name entered), password via stdin only, alongside install
  identifies new partitions by PARTUUID diff.
- Firewall real and on by default (ufw + netfilter modules); Intel
  DRI/Vulkan/VA-API kept for amd64+i386; Flathub GPG verification on;
  copyright files for all packages; reproducible build documented
  (./build.sh, generated El Torito image, packages-manifest.txt).
- Store/settings truthfulness fixes; Bluetooth/CUPS unmasked.
- ISO 486,621,184 bytes. SHA-256
  af1dadcd8ce0123936315c10c095491eda15e45da7c933661e12cdd9e697ae09

## 1.0 — 2026-12-20
- First public release. Installer-only ISO (490 MB), no live mode.
- Liquid glass desktop, always on by default; Ishu Store with 62 apps.
- Intel HD/UHD/Iris/Xe, AMD and Nouveau drivers; Vulkan and 32-bit
  libraries ready for Steam; hardware video decoding for YouTube.
- PipeWire/Bluetooth audio, printer/scanner support, Secure Boot.
- Kernel shown as Linux; about 290 MB idle in a 1 GB machine.
