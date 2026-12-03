#!/usr/bin/env bash
set -Eeuo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
TARGET="${1:-$ROOT/os/out/rootfs}"
fail() { echo "FAIL: $*" >&2; exit 1; }
[[ -d "$TARGET" ]] || fail "rootfs directory missing: $TARGET"
for p in etc/os-release etc/hostname etc/hosts etc/fstab etc/machine-id var/lib/dpkg/status var/lib/win-to-linux/package-manifest.tsv var/lib/win-to-linux/build-manifest.json; do
  [[ -s "$TARGET/$p" || "$p" == etc/machine-id ]] || fail "missing target file: $p"
done
for p in bin/bash usr/bin/apt-get usr/bin/dpkg-query usr/lib/systemd/systemd; do
  [[ -x "$TARGET/$p" ]] || fail "missing target executable: $p"
done
for p in dev proc sys run tmp boot; do [[ -d "$TARGET/$p" ]] || fail "missing target mountpoint: /$p"; done
[[ "$(stat -c %a "$TARGET/tmp")" == 1777 ]] || fail "/tmp must have mode 1777"
grep -q '^NAME="NoEmolaturOS"$' "$TARGET/etc/os-release" || fail "wrong target OS name"
grep -q '^PRETTY_NAME="NoEmolaturOS 0.2 (Noble base)"$' "$TARGET/etc/os-release" || fail "wrong target display name"
grep -q '^ID=noemolaturos$' "$TARGET/etc/os-release" || fail "wrong target OS identity"
grep -q '^noemolaturos$' "$TARGET/etc/hostname" || fail "wrong target hostname"
grep -q '"distribution": "NoEmolaturOS"' "$TARGET/var/lib/win-to-linux/build-manifest.json" || fail "build manifest identity missing"
grep -q '"repository_snapshot":' "$TARGET/var/lib/win-to-linux/build-manifest.json" || fail "repository snapshot not recorded"
dpkg-query --admindir="$TARGET/var/lib/dpkg" -W apt dpkg systemd systemd-sysv sudo ca-certificates linux-image-generic initramfs-tools linux-firmware grub-common grub2-common grub-pc-bin grub-efi-amd64-bin >/dev/null || fail "required base/kernel/boot packages missing"
shopt -s nullglob
kernels=("$TARGET"/boot/vmlinuz-*)
(("${#kernels[@]}" > 0)) || fail "no Linux kernel image in target /boot"
for kernel in "${kernels[@]}"; do
  version="${kernel##*/vmlinuz-}"
  [[ -s "$TARGET/boot/initrd.img-$version" ]] || fail "matching initramfs missing for kernel $version"
  [[ -d "$TARGET/lib/modules/$version" ]] || fail "matching kernel modules missing for kernel $version"
done
[[ -d "$TARGET/lib/modules" ]] || fail "kernel modules directory missing"
python3 - "$TARGET" <<'PY'
import json, pathlib, subprocess, sys
root = pathlib.Path(sys.argv[1])
manifest = root / "var/lib/win-to-linux/package-manifest.tsv"
rows = []
for number, line in enumerate(manifest.read_text().splitlines(), 1):
    fields = line.split("\t")
    if len(fields) != 3 or not all(fields):
        raise SystemExit(f"FAIL: malformed package manifest line {number}")
    rows.append(fields)
if not rows or len({row[0] for row in rows}) != len(rows):
    raise SystemExit("FAIL: package manifest is empty or contains duplicate package names")
data = json.loads((root / "var/lib/win-to-linux/build-manifest.json").read_text())
if data.get("package_count") != len(rows) or data.get("packages") != [
    {"name": p, "version": v, "architecture": a} for p, v, a in rows
]:
    raise SystemExit("FAIL: build provenance does not exactly match the installed package manifest")
status = subprocess.check_output(
    ["dpkg-query", f"--admindir={root}/var/lib/dpkg", "-W", "-f=${binary:Package}\t${Version}\t${Architecture}\n"],
    text=True,
)
installed = {tuple(line.split("\t")) for line in status.splitlines() if line}
if set(map(tuple, rows)) != installed:
    raise SystemExit("FAIL: package manifest differs from the target dpkg database")
print(f"PASS: package database and provenance agree ({len(rows)} packages)")
PY
echo "PASS: standalone rootfs identity, package database, kernel, matching initramfs and modules"
