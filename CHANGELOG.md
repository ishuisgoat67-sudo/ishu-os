# Changelog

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
