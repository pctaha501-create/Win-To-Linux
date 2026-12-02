#!/usr/bin/env bash
set -Eeuo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
TARGET="${1:-$ROOT/os/out/rootfs}"
fail() { echo "FAIL: $*" >&2; exit 1; }
[[ -x "$TARGET/usr/bin/win-to-linux" ]] || fail "NoEmolaturOS Qt shell executable missing"
[[ -x "$TARGET/usr/bin/noemolaturos-desktop-session" ]] || fail "NoEmolaturOS desktop session launcher missing"
[[ -x "$TARGET/usr/bin/Winux11" ]] || fail "Winux11 compatibility command missing"
DESKTOP="$TARGET/etc/xdg/autostart/noemolaturos-shell.desktop"
[[ -f "$DESKTOP" ]] || fail "NoEmolaturOS XFCE autostart entry missing"
grep -q '^Name=NoEmolaturOS Desktop$' "$DESKTOP" || fail "desktop entry has wrong product name"
grep -q '^Comment=Start the NoEmolaturOS desktop workspace$' "$DESKTOP" || fail "desktop entry has wrong product description"
grep -q '^Exec=/usr/bin/noemolaturos-desktop-session$' "$DESKTOP" || fail "autostart entry does not invoke the session launcher"
grep -q '^OnlyShowIn=XFCE;$' "$DESKTOP" || fail "shell autostart is not scoped to XFCE"
grep -q 'win-to-linux --fullscreen' "$TARGET/usr/bin/noemolaturos-desktop-session" || fail "desktop launcher does not start the shell fullscreen"
echo "PASS: NoEmolaturOS Qt desktop shell, XFCE autostart and safe panel recovery launcher are installed"
