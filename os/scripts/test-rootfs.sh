#!/usr/bin/env bash
set -Eeuo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
TARGET="${1:-$ROOT/out/rootfs}"
fail() { echo "FAIL: $*" >&2; exit 1; }
[[ -d "$TARGET" ]] || fail "rootfs directory missing: $TARGET"
for p in etc/os-release etc/hostname etc/hosts etc/fstab etc/machine-id var/lib/dpkg/status var/lib/win-to-linux/package-manifest.tsv var/lib/win-to-linux/build-manifest.json; do
  [[ -s "$TARGET/$p" || "$p" == etc/machine-id ]] || fail "missing target file: $p"
done
for p in bin/bash usr/bin/apt-get usr/bin/dpkg-query usr/lib/systemd/systemd usr/lib/systemd/systemd-sysusers; do
  [[ -x "$TARGET/$p" ]] || fail "missing target executable: $p"
done
for p in dev proc sys run tmp boot; do
  [[ -d "$TARGET/$p" ]] || fail "missing target mountpoint: /$p"
done
[[ "$(stat -c %a "$TARGET/tmp")" == 1777 ]] || fail "/tmp must have mode 1777"
grep -q '^ID=win-to-linux$' "$TARGET/etc/os-release" || fail "wrong target OS identity"
grep -q '"distribution": "Win-To-Linux"' "$TARGET/var/lib/win-to-linux/build-manifest.json" || fail "build manifest identity missing"
grep -q '"repository_snapshot":' "$TARGET/var/lib/win-to-linux/build-manifest.json" || fail "repository snapshot not recorded"
dpkg-query --admindir="$TARGET/var/lib/dpkg" -W apt dpkg systemd systemd-sysv sudo ca-certificates >/dev/null || fail "required package database entries missing"
if grep -qE '(^|[[:space:]])(/usr|/lib|/etc)/' "$TARGET/var/lib/win-to-linux/build-manifest.json"; then
  fail "host filesystem path leaked into build manifest"
fi
echo "PASS: standalone Win-To-Linux rootfs structure, package database and provenance metadata"
