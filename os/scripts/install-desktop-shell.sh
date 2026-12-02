#!/usr/bin/env bash
set -Eeuo pipefail

ROOTFS="${1:?usage: install-desktop-shell.sh ROOTFS_DIR CMAKE_BUILD_DIR}"
BUILD_DIR="${2:?usage: install-desktop-shell.sh ROOTFS_DIR CMAKE_BUILD_DIR}"
fail() { echo "ERROR: $*" >&2; exit 1; }
[[ "$EUID" -eq 0 ]] || fail "run as root; changes are restricted to the target rootfs"
[[ -d "$ROOTFS/etc" && -f "$ROOTFS/var/lib/dpkg/status" ]] || fail "invalid target rootfs"
[[ -f "$BUILD_DIR/build.ninja" || -f "$BUILD_DIR/Makefile" ]] || fail "CMake build directory missing"
command -v cmake >/dev/null 2>&1 || fail "cmake is required"

DESTDIR="$ROOTFS" cmake --install "$BUILD_DIR" --prefix /usr

install -d -m 0755 "$ROOTFS/usr/bin" "$ROOTFS/etc/xdg/autostart"
cat > "$ROOTFS/usr/bin/win-to-linux-desktop-session" <<'LAUNCHER'
#!/usr/bin/env bash
set -u
# This wrapper runs only inside the Win-To-Linux XFCE target session.
if command -v xfce4-panel >/dev/null 2>&1; then
  xfce4-panel --quit >/dev/null 2>&1 || true
fi
/usr/bin/win-to-linux --fullscreen
status=$?
# Restore XFCE's panel if the shell exits or crashes.
if command -v xfce4-panel >/dev/null 2>&1; then
  xfce4-panel --restart >/dev/null 2>&1 || xfce4-panel >/dev/null 2>&1 &
fi
exit "$status"
LAUNCHER
chmod 0755 "$ROOTFS/usr/bin/win-to-linux-desktop-session"
cat > "$ROOTFS/etc/xdg/autostart/win-to-linux-shell.desktop" <<'DESKTOP'
[Desktop Entry]
Type=Application
Name=Win-To-Linux Desktop Shell
Comment=Start the Win-To-Linux desktop workspace
Exec=/usr/bin/win-to-linux-desktop-session
TryExec=/usr/bin/win-to-linux
Terminal=false
OnlyShowIn=XFCE;
X-GNOME-Autostart-enabled=true
DESKTOP
chmod 0644 "$ROOTFS/etc/xdg/autostart/win-to-linux-shell.desktop"
echo "PASS: Win-To-Linux Qt shell installed and registered for the target XFCE session"
