#!/usr/bin/env bash
set -Eeuo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
TARGET="${1:-$ROOT/os/out/rootfs}"
fail() { echo "FAIL: $*" >&2; exit 1; }
[[ -x "$TARGET/usr/bin/win-to-linux" ]] || fail "Win-To-Linux Qt shell executable missing"
[[ -x "$TARGET/usr/bin/win-to-linux-desktop-session" ]] || fail "desktop session launcher missing"
[[ -x "$TARGET/usr/bin/Winux11" ]] || fail "Winux11 compatibility command missing"
[[ -f "$TARGET/etc/xdg/autostart/win-to-linux-shell.desktop" ]] || fail "XFCE autostart entry missing"
grep -q '^Exec=/usr/bin/win-to-linux-desktop-session$' "$TARGET/etc/xdg/autostart/win-to-linux-shell.desktop" || fail "autostart entry does not invoke the session launcher"
grep -q '^OnlyShowIn=XFCE;$' "$TARGET/etc/xdg/autostart/win-to-linux-shell.desktop" || fail "shell autostart is not scoped to XFCE"
grep -q 'win-to-linux --fullscreen' "$TARGET/usr/bin/win-to-linux-desktop-session" || fail "desktop launcher does not start the shell fullscreen"
echo "PASS: Qt desktop shell, XFCE autostart and safe panel recovery launcher are installed"
