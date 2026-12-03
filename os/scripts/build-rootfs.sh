#!/usr/bin/env bash
set -Eeuo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SUITE="${WTL_SUITE:-noble}"
ARCH="${WTL_ARCH:-amd64}"
SNAPSHOT="${WTL_SNAPSHOT:-20261201T000000Z}"
MIRROR="${WTL_MIRROR:-https://snapshot.ubuntu.com/ubuntu/${SNAPSHOT}/}"
COMPONENTS="${WTL_COMPONENTS:-main,restricted,universe,multiverse}"
OUT="${WTL_OUT_DIR:-$ROOT/os/out}"
TARGET="$OUT/rootfs"

fail() { printf 'ERROR: %s\n' "$*" >&2; exit 1; }
[[ "$EUID" -eq 0 ]] || fail "run this script as root (the build host itself is not modified)"
command -v mmdebstrap >/dev/null 2>&1 || fail "mmdebstrap is required"
command -v python3 >/dev/null 2>&1 || fail "python3 is required"
[[ "$SUITE" =~ ^[a-z][a-z0-9.-]+$ ]] || fail "invalid suite: $SUITE"
[[ "$ARCH" =~ ^[a-z0-9_-]+$ ]] || fail "invalid architecture: $ARCH"
[[ "$SNAPSHOT" =~ ^[0-9]{8}T[0-9]{6}Z$ ]] || fail "WTL_SNAPSHOT must look like YYYYMMDDTHHMMSSZ"
[[ "$COMPONENTS" =~ ^[a-z,]+$ ]] || fail "invalid repository components"
[[ ! -e "$TARGET" ]] || fail "refusing to overwrite existing target: $TARGET (move it aside explicitly)"
install -d -m 0755 "$OUT"

packages=()
for file in "$ROOT/os/config/packages-common.txt" "$ROOT/os/config/packages-deb.txt"; do
  [[ -f "$file" ]] || fail "missing package manifest: $file"
  while IFS= read -r package || [[ -n "$package" ]]; do
    [[ -z "$package" || "$package" =~ ^# ]] && continue
    [[ "$package" =~ ^[a-z0-9][a-z0-9+.-]+$ ]] || fail "invalid package token '$package' in $file"
    packages+=("$package")
  done < "$file"
done
(("${#packages[@]}" > 0)) || fail "package manifests are empty"
for required in apt dpkg systemd systemd-sysv sudo ca-certificates; do
  printf '%s\n' "${packages[@]}" | grep -Fxq "$required" || fail "required base package missing from manifests: $required"
done
include="$(IFS=,; printf '%s' "${packages[*]}")"

printf 'Building isolated rootfs: suite=%s arch=%s snapshot=%s\n' "$SUITE" "$ARCH" "$SNAPSHOT"
printf 'Build mirror: %s\n' "$MIRROR"
# Snapshot mirrors can transiently return 5xx responses. Retry individual
# APT downloads and restart a failed bootstrap from a clean target directory.
mmdebstrap_args=(
  --variant=minbase
  --architectures="$ARCH"
  --components="$COMPONENTS"
  --aptopt='Acquire::Check-Valid-Until "false"'
  --aptopt='Acquire::Retries "5"'
  --aptopt='Acquire::http::Timeout "30"'
  --aptopt='Acquire::https::Timeout "30"'
  --include="$include"
)
attempt=1
while :; do
  if mmdebstrap --verbose "${mmdebstrap_args[@]}" "$SUITE" "$TARGET" "$MIRROR"; then
    break
  fi
  if (( attempt >= 3 )); then
    fail "mmdebstrap failed after $attempt attempts; inspect the download errors above"
  fi
  printf 'WARNING: rootfs bootstrap failed (attempt %s/3); cleaning partial target and retrying\n' "$attempt" >&2
  rm -rf -- "$TARGET"
  sleep "$((attempt * 15))"
  attempt=$((attempt + 1))
done

install -d "$TARGET/var/lib/win-to-linux" "$TARGET/var/lib/dbus" "$TARGET/dev" "$TARGET/proc" "$TARGET/sys" "$TARGET/run" "$TARGET/tmp" "$TARGET/boot"
printf 'noemolaturos\n' > "$TARGET/etc/hostname"
cat > "$TARGET/etc/hosts" <<'HOSTS'
127.0.0.1 localhost
127.0.1.1 noemolaturos
::1 localhost ip6-localhost ip6-loopback
HOSTS
: > "$TARGET/etc/machine-id"
ln -snf /etc/machine-id "$TARGET/var/lib/dbus/machine-id"
chmod 1777 "$TARGET/tmp"
cat > "$TARGET/etc/fstab" <<'FSTAB'
# Populated by the NoEmolaturOS installer for the target machine.
FSTAB
cat > "$TARGET/etc/os-release" <<OSREL
NAME="NoEmolaturOS"
PRETTY_NAME="NoEmolaturOS 0.2 (Noble base)"
ID=noemolaturos
ID_LIKE="ubuntu debian"
VERSION_ID="0.2"
VERSION="0.2"
VERSION_CODENAME="$SUITE"
HOME_URL="https://github.com/pctaha501-create/NoEmolaturOS"
OSREL

dpkg-query --admindir="$TARGET/var/lib/dpkg" -W -f='${binary:Package}\t${Version}\t${Architecture}\n' | sort \
  > "$TARGET/var/lib/win-to-linux/package-manifest.tsv"
epoch="$(date -u -d "${SNAPSHOT:0:8} ${SNAPSHOT:9:2}:${SNAPSHOT:11:2}:${SNAPSHOT:13:2}" +%s)"
python3 - "$TARGET" "$SUITE" "$ARCH" "$SNAPSHOT" "$MIRROR" "$COMPONENTS" "$epoch" <<'PY'
import json, pathlib, sys
root = pathlib.Path(sys.argv[1])
suite, arch, snapshot, mirror, components, epoch = sys.argv[2:]
manifest = root / "var/lib/win-to-linux/package-manifest.tsv"
packages = []
for line in manifest.read_text().splitlines():
    fields = line.split("\t")
    if len(fields) == 3:
        packages.append({"name": fields[0], "version": fields[1], "architecture": fields[2]})
data = {
    "distribution": "NoEmolaturOS",
    "release": "0.2",
    "base": "Ubuntu",
    "suite": suite,
    "architecture": arch,
    "repository_snapshot": snapshot,
    "build_mirror": mirror,
    "components": components.split(","),
    "source_date_epoch": int(epoch),
    "package_count": len(packages),
    "packages": packages,
}
(root / "var/lib/win-to-linux/build-manifest.json").write_text(json.dumps(data, indent=2, sort_keys=True) + "\n")
PY

chroot "$TARGET" /usr/bin/apt-get clean
rm -rf "$TARGET/var/lib/apt/lists/"*
printf 'PASS: rootfs assembled at %s (%s packages)\n' "$TARGET" "${#packages[@]}"
bash "$ROOT/os/scripts/test-rootfs.sh" "$TARGET"

# Configure the target's graphical login. This only writes inside TARGET.
install -d -m 0755 "$TARGET/etc/lightdm/lightdm.conf.d" "$TARGET/etc/X11"
printf '%s\n' '/usr/sbin/lightdm' > "$TARGET/etc/X11/default-display-manager"
cat > "$TARGET/etc/lightdm/lightdm.conf.d/50-noemolaturos.conf" <<'LIGHTDM'
[Seat:*]
greeter-session=lightdm-gtk-greeter
user-session=xfce
allow-guest=false
LIGHTDM
systemctl --root="$TARGET" set-default graphical.target
systemctl --root="$TARGET" enable lightdm.service
printf 'PASS: XFCE desktop session and LightDM configured in target rootfs\n'
bash "$ROOT/os/scripts/test-desktop-session.sh" "$TARGET"
