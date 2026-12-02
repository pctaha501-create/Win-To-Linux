#!/usr/bin/env bash
set -Eeuo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
TARGET="${1:-$ROOT/os/out/rootfs}"
fail() { echo "FAIL: $*" >&2; exit 1; }
[[ -d "$TARGET" ]] || fail "rootfs missing: $TARGET"
for package in xorg xfce4 xfce4-session lightdm lightdm-gtk-greeter mesa-vulkan-drivers xvfb; do
  dpkg-query --admindir="$TARGET/var/lib/dpkg" -W -f='${Status}' "$package" 2>/dev/null | grep -q 'install ok installed' || fail "desktop package not installed: $package"
done
[[ -x "$TARGET/usr/bin/Xorg" ]] || fail "Xorg server executable missing"
[[ -x "$TARGET/usr/bin/xfce4-session" ]] || fail "XFCE session executable missing"
[[ -x "$TARGET/usr/sbin/lightdm" ]] || fail "LightDM executable missing"
[[ -f "$TARGET/usr/share/xsessions/xfce.desktop" ]] || fail "XFCE X session descriptor missing"
[[ -f "$TARGET/etc/lightdm/lightdm.conf.d/50-noemolaturos.conf" ]] || fail "NoEmolaturOS LightDM configuration missing"
grep -q '^/usr/sbin/lightdm$' "$TARGET/etc/X11/default-display-manager" || fail "default display manager is not LightDM"
[[ -L "$TARGET/etc/systemd/system/default.target" ]] || fail "systemd default target link missing"
[[ "$(readlink "$TARGET/etc/systemd/system/default.target")" == *graphical.target ]] || fail "default systemd target is not graphical.target"
[[ -d "$TARGET/usr/lib/x86_64-linux-gnu/dri" || -d "$TARGET/usr/lib/aarch64-linux-gnu/dri" ]] || fail "Mesa DRI driver directory missing"
echo "PASS: Xorg, XFCE session, LightDM, Mesa, graphical.target and desktop configuration are present"
