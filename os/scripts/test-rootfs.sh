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
for p in dev proc sys run tmp boot; do
  [[ -d "$TARGET/$p" ]] || fail "missing target mountpoint: /$p"
done
[[ "$(stat -c %a "$TARGET/tmp")" == 1777 ]] || fail "/tmp must have mode 1777"
grep -q '^ID=noemolaturos "$TARGET/etc/os-release" || fail "wrong target OS identity"
grep -q '"distribution": "NoEmolaturOS"' "$TARGET/var/lib/win-to-linux/build-manifest.json" || fail "build manifest identity missing"
grep -q '"repository_snapshot":' "$TARGET/var/lib/win-to-linux/build-manifest.json" || fail "repository snapshot not recorded"
dpkg-query --admindir="$TARGET/var/lib/dpkg" -W apt dpkg systemd systemd-sysv sudo ca-certificates linux-image-generic initramfs-tools linux-firmware grub-common grub2-common grub-pc-bin grub-efi-amd64-bin >/dev/null || fail "required base/kernel/boot packages missing"
compgen -G "$TARGET/boot/vmlinuz-*" >/dev/null || fail "no Linux kernel image in target /boot"
compgen -G "$TARGET/boot/initrd.img-*" >/dev/null || fail "no initramfs image in target /boot"
[[ -d "$TARGET/lib/modules" ]] || fail "kernel modules directory missing"
echo "PASS: standalone rootfs, kernel, initramfs, bootloader modules, package database and provenance metadata"
 "$TARGET/etc/os-release" || fail "wrong target OS identity"
grep -q '"distribution": "Win-To-Linux"' "$TARGET/var/lib/win-to-linux/build-manifest.json" || fail "build manifest identity missing"
grep -q '"repository_snapshot":' "$TARGET/var/lib/win-to-linux/build-manifest.json" || fail "repository snapshot not recorded"
dpkg-query --admindir="$TARGET/var/lib/dpkg" -W apt dpkg systemd systemd-sysv sudo ca-certificates linux-image-generic initramfs-tools linux-firmware grub-common grub2-common grub-pc-bin grub-efi-amd64-bin >/dev/null || fail "required base/kernel/boot packages missing"
compgen -G "$TARGET/boot/vmlinuz-*" >/dev/null || fail "no Linux kernel image in target /boot"
compgen -G "$TARGET/boot/initrd.img-*" >/dev/null || fail "no initramfs image in target /boot"
[[ -d "$TARGET/lib/modules" ]] || fail "kernel modules directory missing"
echo "PASS: standalone rootfs, kernel, initramfs, bootloader modules, package database and provenance metadata"
