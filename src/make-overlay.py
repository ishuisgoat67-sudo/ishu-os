#!/usr/bin/env python3
"""Write Ishu OS overlay files (configs, scripts, desktop entries, themes)."""
import os, stat
BASE = os.path.join(os.path.dirname(__file__), "..", "overlay")

def w(path, content, mode=0o644):
    full = os.path.join(BASE, path)
    os.makedirs(os.path.dirname(full), exist_ok=True)
    with open(full, "w") as f: f.write(content)
    os.chmod(full, mode)
    print(path)

# ---- identity ----
w("etc/os-release", '''PRETTY_NAME="Ishu OS 1.0"
NAME="Ishu OS"
VERSION_ID="1.0"
VERSION="1.0"
ID=ishu
ID_LIKE=debian
HOME_URL="https://ishu.os/"
SUPPORT_URL="https://ishu.os/support"
BUG_REPORT_URL="https://ishu.os/support"
''')
w("usr/lib/os-release", open(os.path.join(BASE,"etc/os-release")).read())
w("etc/lsb-release", 'DISTRIB_ID=Ishu\nDISTRIB_RELEASE=1.0\nDISTRIB_DESCRIPTION="Ishu OS 1.0"\n')
w("etc/issue", "Ishu OS 1.0\n")
w("etc/issue.net", "Ishu OS 1.0\n")
w("etc/motd", "Welcome to Ishu OS 1.0\n")
w("etc/hostname", "ishu\n")
w("etc/hosts", "127.0.0.1 localhost\n127.0.1.1 ishu\n::1 localhost ip6-localhost ip6-loopback\n")

w("usr/local/bin/ishu-info", '''#!/bin/sh
mem=$(awk '/MemTotal/{printf "%d MB", $2/1024}' /proc/meminfo)
echo "OS: Ishu OS 1.0"
echo "Kernel: Ishuix Kernel 1.0"
echo "Desktop: Ishu Desktop"
echo "Store: Ishu Store"
echo "Device: $(hostname)"
echo "Memory: $mem"
''', 0o755)
w("usr/local/bin/ishuix-info", "#!/bin/sh\nexec /usr/local/bin/ishu-info\n", 0o755)

# ---- apt config (plumbing) ----
w("etc/apt/apt.conf.d/99-ishu", 'APT::Install-Recommends "false";\nAPT::Install-Suggests "false";\nAcquire::Languages "none";\n')
w("etc/apt/sources.list.d/ishu.sources", '''Types: deb
URIs: https://deb.debian.org/debian
Suites: trixie trixie-updates
Components: main contrib non-free-firmware
Signed-By: /usr/share/keyrings/debian-archive-keyring.gpg

Types: deb
URIs: https://security.debian.org/debian-security
Suites: trixie-security
Components: main contrib non-free-firmware
Signed-By: /usr/share/keyrings/debian-archive-keyring.gpg
''')

# ---- tuning ----
w("etc/sysctl.d/99-ishu.conf", """vm.swappiness=100
vm.vfs_cache_pressure=100
vm.dirty_background_ratio=5
vm.dirty_ratio=10
vm.page-cluster=0
""")
w("etc/systemd/journald.conf.d/ishu.conf", "[Journal]\nSystemMaxUse=16M\nRuntimeMaxUse=8M\n")
w("usr/local/bin/ishu-zram", '''#!/bin/sh
# compressed RAM swap, sized to machine
modprobe zram 2>/dev/null || exit 0
[ -e /sys/block/zram0 ] || exit 0
grep -q zram0 /proc/swaps && exit 0
echo zstd > /sys/block/zram0/comp_algorithm 2>/dev/null || echo lz4 > /sys/block/zram0/comp_algorithm 2>/dev/null
mem=$(awk '/MemTotal/{print $2}' /proc/meminfo)
echo $((mem*1024)) > /sys/block/zram0/disksize
mkswap /dev/zram0 >/dev/null 2>&1
swapon -p 100 /dev/zram0
''', 0o755)
w("etc/systemd/system/ishu-zram.service", """[Unit]
Description=Ishu compressed memory
After=local-fs.target
[Service]
Type=oneshot
ExecStart=/usr/local/bin/ishu-zram
RemainAfterExit=yes
[Install]
WantedBy=multi-user.target
""")

# ---- networking: wired automatic, wireless on demand ----
w("etc/systemd/network/20-wired.network", """[Match]
Name=en* eth*
[Network]
DHCP=yes
[DHCPv4]
RouteMetric=10
""")
w("etc/systemd/network/25-wireless.network", """[Match]
Name=wl*
[Network]
DHCP=yes
IgnoreCarrierLoss=3s
[DHCPv4]
RouteMetric=20
""")
w("etc/iwd/main.conf", "[General]\nEnableNetworkConfiguration=false\n[Settings]\nAutoConnect=true\n")

# ---- session ----
w("usr/local/bin/ishu-session", '''#!/bin/sh
# Ishu Desktop session
export XDG_CURRENT_DESKTOP=Ishu
export DESKTOP_SESSION=ishu
export QT_QPA_PLATFORM=xcb
export QT_STYLE_OVERRIDE=Fusion
mkdir -p "$HOME/.config/ishu" "$HOME/Desktop" "$HOME/Documents" "$HOME/Downloads" "$HOME/Pictures" "$HOME/Music"
[ -f "$HOME/.config/ishu/theme" ] || echo dark > "$HOME/.config/ishu/theme"
xsetroot -solid "#10101c" 2>/dev/null
# effects: off on low memory or safe graphics
mem=$(awk '/MemTotal/{print $2}' /proc/meminfo)
if grep -q "ishu.safe" /proc/cmdline || [ "$mem" -lt 1600000 ]; then
  picom --config "$HOME/.config/ishu/picom-lite.conf" -b 2>/dev/null
else
  picom --config "$HOME/.config/ishu/picom.conf" -b 2>/dev/null
fi
ishu-shell wallpaper &
ishu-shell bar &
ishu-shell dock &
if grep -q "ishu.install" /proc/cmdline; then
  (sleep 2; ishu-shell installer) &
fi
exec openbox
''', 0o755)
w("etc/skel/.xinitrc", "exec dbus-run-session /usr/local/bin/ishu-session\n")
w("etc/skel/.bash_profile", '''if [ -z "$DISPLAY" ] && [ "$(tty)" = "/dev/tty1" ]; then
  exec startx >/dev/null 2>&1
fi
''')
w("etc/skel/.bashrc", '''export PS1='\\[\\e[36m\\]ishu\\[\\e[0m\\] \\w \\$ '
alias ll='ls -la'
''')
w("etc/pam.d/ishu-lock", "auth required pam_unix.so\naccount required pam_unix.so\n")

# ---- window manager config (traffic lights left) ----
w("etc/skel/.config/openbox/rc.xml", '''<?xml version="1.0" encoding="UTF-8"?>
<openbox_config xmlns="http://openbox.org/3.4/rc">
<resistance><strength>10</strength><screen_edge_strength>20</screen_edge_strength></resistance>
<focus><focusNew>yes</focusNew><followMouse>no</followMouse><focusLast>yes</focusLast><underMouse>no</underMouse><focusDelay>0</focusDelay><raiseOnFocus>no</raiseOnFocus></focus>
<placement><policy>Smart</policy><center>yes</center><monitor>Primary</monitor><primaryMonitor>1</primaryMonitor></placement>
<theme><name>Ishu</name><titleLayout>CIML</titleLayout><keepBorder>no</keepBorder><animateIconify>no</animateIconify>
<font place="ActiveWindow"><name>Inter</name><size>11</size><weight>bold</weight></font>
<font place="InactiveWindow"><name>Inter</name><size>11</size></font>
<font place="MenuHeader"><name>Inter</name><size>11</size><weight>bold</weight></font>
<font place="MenuItem"><name>Inter</name><size>11</size></font></theme>
<desktops><number>2</number><firstdesk>1</firstdesk><names><name>One</name><name>Two</name></names><popupTime>0</popupTime></desktops>
<resize><drawContents>yes</drawContents><popupShow>Nonpixel</popupShow><popupPosition>Center</popupPosition></resize>
<margins><top>34</top><bottom>0</bottom><left>0</left><right>0</right></margins>
<dock><position>Bottom</position><floatingX>0</floatingX><floatingY>0</floatingY><noStrut>no</noStrut><stacking>Above</stacking><direction>Horizontal</direction><autoHide>no</autoHide><hideDelay>300</hideDelay><showDelay>0</showDelay><moveButton>A-Left</moveButton></dock>
<keyboard>
<keybind key="W-space"><action name="Execute"><command>ishu-shell search</command></action></keybind>
<keybind key="W-t"><action name="Execute"><command>qterminal</command></action></keybind>
<keybind key="W-e"><action name="Execute"><command>pcmanfm-qt</command></action></keybind>
<keybind key="W-l"><action name="Execute"><command>ishu-shell lock</command></action></keybind>
<keybind key="A-Tab"><action name="NextWindow"><finalactions><action name="Focus"/><action name="Raise"/><action name="Unshade"/></finalactions></action></keybind>
<keybind key="A-F4"><action name="Close"/></keybind>
<keybind key="W-d"><action name="ToggleShowDesktop"/></keybind>
</keyboard>
<mouse>
<dragThreshold>8</dragThreshold><doubleClickTime>400</doubleClickTime><screenEdgeWarpTime>0</screenEdgeWarpTime>
<context name="Frame">
<mousebind button="A-Left" action="Press"><action name="Focus"/><action name="Raise"/></mousebind>
<mousebind button="A-Left" action="Drag"><action name="Move"/></mousebind>
<mousebind button="A-Right" action="Drag"><action name="Resize"/></mousebind>
</context>
<context name="Titlebar">
<mousebind button="Left" action="Drag"><action name="Move"/></mousebind>
<mousebind button="Left" action="DoubleClick"><action name="ToggleMaximize"/></mousebind>
</context>
<context name="Close"><mousebind button="Left" action="Click"><action name="Close"/></mousebind></context>
<context name="Iconify"><mousebind button="Left" action="Click"><action name="Iconify"/></mousebind></context>
<context name="Maximize"><mousebind button="Left" action="Click"><action name="ToggleMaximize"/></mousebind></context>
<context name="Desktop">
<mousebind button="Right" action="Press"><action name="ShowMenu"><menu>root-menu</menu></action></mousebind>
</context>
</mouse>
<menu><file>menu.xml</file><hideDelay>200</hideDelay><middle>no</middle><submenuShowDelay>100</submenuShowDelay><submenuHideDelay>400</submenuHideDelay><showIcons>yes</showIcons><manageDesktops>yes</manageDesktops></menu>
<applications>
<application class="ishu-shell" title="Ishu Store"><decor>yes</decor></application>
</applications>
</openbox_config>
''')
w("etc/skel/.config/openbox/menu.xml", '''<?xml version="1.0" encoding="UTF-8"?>
<openbox_menu xmlns="http://openbox.org/3.4/menu">
<menu id="root-menu" label="Ishu OS">
<item label="Ishu Files"><action name="Execute"><command>pcmanfm-qt</command></action></item>
<item label="Ishu Apps"><action name="Execute"><command>ishu-shell apps</command></action></item>
<item label="Ishu Store"><action name="Execute"><command>ishu-shell store</command></action></item>
<item label="Ishu Notes"><action name="Execute"><command>featherpad</command></action></item>
<item label="Ishu Terminal"><action name="Execute"><command>qterminal</command></action></item>
<item label="Ishu Settings"><action name="Execute"><command>ishu-shell settings</command></action></item>
<separator/>
<item label="Lock"><action name="Execute"><command>ishu-shell lock</command></action></item>
<item label="Restart"><action name="Execute"><command>systemctl reboot</command></action></item>
<item label="Shut Down"><action name="Execute"><command>systemctl poweroff</command></action></item>
</menu>
</openbox_menu>
''')

# ---- window theme ----
themerc = """window.active.title.bg: solid flat
window.active.title.bg.color: #2b2b34
window.inactive.title.bg: solid flat
window.inactive.title.bg.color: #232329
window.active.label.text.color: #f5f5f7
window.inactive.label.text.color: #9a9aa5
window.label.text.justify: center
window.active.border.color: #3c3c46
window.inactive.border.color: #2e2e36
border.width: 1
padding.width: 10
padding.height: 7
window.handle.width: 0
window.client.padding.width: 0
window.client.padding.height: 0
menu.title.bg: solid flat
menu.title.bg.color: #2b2b34
menu.title.text.color: #f5f5f7
menu.items.bg: solid flat
menu.items.bg.color: #26262e
menu.items.text.color: #f0f0f4
menu.items.active.bg: solid flat
menu.items.active.bg.color: #0a84ff
menu.items.active.text.color: #ffffff
menu.border.color: #3c3c46
menu.border.width: 1
menu.separator.color: #3c3c46
menu.overlap.x: 0
menu.overlap.y: 0
osd.bg: solid flat
osd.bg.color: #26262e
osd.label.text.color: #f5f5f7
osd.border.color: #3c3c46
osd.border.width: 1
window.active.button.unpressed.image.color: #ffffff
window.inactive.button.unpressed.image.color: #77777f
"""
w("usr/share/themes/Ishu/openbox-3/themerc", themerc)
w("usr/share/themes/Ishu/index.theme", "[Desktop Entry]\nName=Ishu\nComment=Ishu Desktop theme\n")
# traffic-light button pixmaps (xbm masks, colored via themerc image colors is mono;
# use per-button colors through separate themerc keys supported by openbox)
for name, bits in [
    ("close", ["01111110","11111111","11111111","11111111","11111111","11111111","11111111","01111110"]),
    ("iconify", ["01111110","11111111","11111111","11111111","11111111","11111111","11111111","01111110"]),
    ("max", ["01111110","11111111","11111111","11111111","11111111","11111111","11111111","01111110"]),
    ("max_toggled", ["01111110","11111111","11111111","11111111","11111111","11111111","11111111","01111110"]),
]:
    rows = []
    for row in bits:
        v = 0
        for i, ch in enumerate(row):
            if ch == '1': v |= (1 << i)
        rows.append(f"0x{v:02x}")
    w(f"usr/share/themes/Ishu/openbox-3/{name}.xbm",
      f"#define {name}_width 8\n#define {name}_height 8\nstatic unsigned char {name}_bits[] = {{{','.join(rows)}}};\n")
# per-button colors
extra = """
window.active.button.close.unpressed.image.color: #ff5f57
window.active.button.iconify.unpressed.image.color: #febc2e
window.active.button.max.unpressed.image.color: #28c840
window.inactive.button.close.unpressed.image.color: #5a5a64
window.inactive.button.iconify.unpressed.image.color: #5a5a64
window.inactive.button.max.unpressed.image.color: #5a5a64
"""
with open(os.path.join(BASE,"usr/share/themes/Ishu/openbox-3/themerc"),"a") as f: f.write(extra)

# ---- compositor ----
picom_common = """shadow = true;
shadow-radius = 18;
shadow-opacity = 0.35;
shadow-offset-x = -9;
shadow-offset-y = -6;
fading = true;
fade-in-step = 0.08;
fade-out-step = 0.08;
corner-radius = 12;
rounded-corners-exclude = [ "window_type = 'dock'", "window_type = 'desktop'" ];
backend = "xrender";
vsync = false;
mark-wmwin-focused = true;
detect-rounded-corners = true;
detect-client-opacity = true;
use-damage = true;
"""
w("etc/skel/.config/ishu/picom.conf", picom_common + """blur-method = "dual_kawase";
blur-strength = 5;
blur-background-exclude = [ "window_type = 'desktop'" ];
""")
w("etc/skel/.config/ishu/picom-lite.conf", picom_common.replace("shadow-radius = 18;","shadow-radius = 10;"))

# ---- icon theme ----
w("usr/share/icons/Ishu-Icons/index.theme", """[Icon Theme]
Name=Ishu-Icons
Comment=Ishu Desktop icons
Inherits=hicolor
Directories=apps,places,mimetypes
[apps]
Size=128
Type=Scalable
MinSize=16
MaxSize=256
[places]
Size=128
Type=Scalable
MinSize=16
MaxSize=256
[mimetypes]
Size=128
Type=Scalable
MinSize=16
MaxSize=256
""")

# ---- desktop entries (visible names only Ishu) ----
def desktop(fn, name, comment, exec_, icon, cats="Utility;"):
    w(f"usr/share/applications/{fn}", f"""[Desktop Entry]
Type=Application
Name={name}
Comment={comment}
Exec={exec_}
Icon={icon}
Categories={cats}
Terminal=false
""")
desktop("ishu-files.desktop","Ishu Files","Browse your files","pcmanfm-qt","/usr/share/ishu/icons/files.svg","System;FileManager;")
desktop("ishu-apps.desktop","Ishu Apps","All your apps","ishu-shell apps","/usr/share/ishu/icons/apps.svg")
desktop("ishu-store.desktop","Ishu Store","Get apps for Ishu OS","ishu-shell store","/usr/share/ishu/icons/store.svg")
desktop("ishu-notes.desktop","Ishu Notes","Write notes","featherpad","/usr/share/ishu/icons/notes.svg")
desktop("ishu-terminal.desktop","Ishu Terminal","Command line","qterminal","/usr/share/ishu/icons/terminal.svg")
desktop("ishu-settings.desktop","Ishu Settings","Settings for Ishu OS","ishu-shell settings","/usr/share/ishu/icons/settings.svg")
desktop("ishu-search.desktop","Ishu Search","Search apps and files","ishu-shell search","/usr/share/ishu/icons/apps.svg")
desktop("ishu-installer.desktop","Install Ishu OS","Install Ishu OS on this device","ishu-shell installer","/usr/share/ishu/icons/logo-dark.svg")

# ---- app configs in skel ----
w("etc/skel/.config/pcmanfm-qt/default/settings.conf", """[System]
IconTheme=Ishu-Icons
[Behavior]
SingleClick=false
[Thumbnail]
ShowThumbnails=true
""")
w("etc/skel/.config/qterminal.org/qterminal.ini", """[General]
fontFamily=DejaVu Sans Mono
fontSize=11
colorScheme=Ishu
[MainWindow]
FixedSize=false
""")
w("etc/skel/.config/ishu/theme", "dark\n")
w("etc/skel/.config/gtk-3.0/settings.ini", "[Settings]\ngtk-icon-theme-name=Ishu-Icons\ngtk-font-name=Inter 11\n")

# ---- installer backend ----
w("usr/local/bin/ishu-installer-backend", '''#!/bin/bash
# Ishu OS installer backend: disk username password
set -e
DISK="$1"; USERNAME="$2"; PASSWORD="$3"
echo "Preparing $DISK ..."
# partition: 512M EFI + rest root (GPT); BIOS boot via grub i386-pc on protective MBR area
sfdisk --wipe always "$DISK" <<EOF
label: gpt
size=512M, type=U
type=L
EOF
partprobe "$DISK" 2>/dev/null || true
sleep 2
if echo "$DISK" | grep -qE 'nvme|mmcblk'; then P1="${DISK}p1"; P2="${DISK}p2"; else P1="${DISK}1"; P2="${DISK}2"; fi
mkfs.vfat -F32 -n ISHU-EFI "$P1" >/dev/null
mkfs.ext4 -F -L IshuOS "$P2" >/dev/null
mkdir -p /mnt/ishu-target
mount "$P2" /mnt/ishu-target
mkdir -p /mnt/ishu-target/boot/efi
mount "$P1" /mnt/ishu-target/boot/efi
echo "Copying Ishu OS ..."
rsync -aAX --exclude=/proc --exclude=/sys --exclude=/dev --exclude=/run --exclude=/tmp --exclude=/mnt / /mnt/ishu-target/
mkdir -p /mnt/ishu-target/{proc,sys,dev,run,tmp,mnt}
chmod 1777 /mnt/ishu-target/tmp
ROOTUUID=$(blkid -s UUID -o value "$P2")
EFIUUID=$(blkid -s UUID -o value "$P1")
cat > /mnt/ishu-target/etc/fstab <<EOF
UUID=$ROOTUUID / ext4 defaults,noatime 0 1
UUID=$EFIUUID /boot/efi vfat umask=0077 0 2
EOF
echo "Setting up your account ..."
chroot /mnt/ishu-target /bin/bash -c "
  id $USERNAME >/dev/null 2>&1 || useradd -m -s /bin/bash -G sudo,audio,video,netdev $USERNAME
  echo '$USERNAME:$PASSWORD' | chpasswd
  rm -f /etc/sudoers.d/ishu-live
  systemctl enable systemd-networkd iwd ishu-zram 2>/dev/null || true
  update-initramfs -u -k all 2>/dev/null || true
"
echo "Installing boot loader ..."
for d in dev proc sys run; do mount --bind /$d /mnt/ishu-target/$d; done
chroot /mnt/ishu-target grub-install --target=x86_64-efi --efi-directory=/boot/efi --bootloader-id="Ishu OS" --recheck 2>/dev/null || true
chroot /mnt/ishu-target grub-install --target=i386-pc --recheck "$DISK" 2>/dev/null || true
cat > /mnt/ishu-target/boot/grub/grub.cfg <<EOF
set timeout=3
set default=0
insmod part_gpt
insmod ext2
menuentry "Ishu OS" {
  search --no-floppy --fs-uuid --set=root $ROOTUUID
  linux /boot/vmlinuz root=UUID=$ROOTUUID rw quiet splash loglevel=0 vt.global_cursor_default=0
  initrd /boot/initrd.img
}
menuentry "Ishu OS Safe Graphics" {
  search --no-floppy --fs-uuid --set=root $ROOTUUID
  linux /boot/vmlinuz root=UUID=$ROOTUUID rw quiet splash loglevel=0 vt.global_cursor_default=0 nomodeset ishu.safe
  initrd /boot/initrd.img
}
EOF
# ensure kernel links exist
chroot /mnt/ishu-target /bin/bash -c 'ln -sf $(ls /boot/vmlinuz-* | head -1 | sed s#/boot/##) /boot/vmlinuz; ln -sf $(ls /boot/initrd.img-* | head -1 | sed s#/boot/##) /boot/initrd.img' || true
for d in run sys proc dev; do umount /mnt/ishu-target/$d 2>/dev/null || true; done
umount /mnt/ishu-target/boot/efi /mnt/ishu-target
echo "Done."
''', 0o755)

# ---- audit helper (used in test boot) ----
w("usr/local/bin/ishu-audit", '''#!/bin/sh
{
echo "== ISHU AUDIT =="
cat /etc/os-release
ishu-info
echo "uname-s: $(uname -s)"
echo "uname-r: $(uname -r)"
free -m
df -h / | tail -1
echo "zram:"; cat /proc/swaps
echo "forbidden packages:"
for p in gnome gnome-shell gnome-software gnome-terminal gnome-control-center gnome-session gdm3 mutter nautilus epiphany-browser gedit evince libadwaita-1-0 adwaita-icon-theme tracker evolution plasma-desktop plasma-discover xfce4 mate-desktop-environment cinnamon snapd; do
  dpkg-query -W -f='${Package}\n' "$p" 2>/dev/null
done
echo "forbidden-end"
ishu-shell selftest
echo "desktop entries:"; ls /usr/share/applications/
echo "== AUDIT DONE =="
} > /dev/ttyS0 2>&1
''', 0o755)
w("etc/systemd/system/ishu-audit.service", """[Unit]
Description=Ishu audit
After=multi-user.target
ConditionKernelCommandLine=ishu.audit
[Service]
Type=oneshot
ExecStart=/bin/sh -c 'sleep 8; /usr/local/bin/ishu-audit; sleep 2; systemctl poweroff'
[Install]
WantedBy=multi-user.target
""")
print("overlay done")
