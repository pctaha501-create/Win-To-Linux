#!/usr/bin/env bash
set -Eeuo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
for manifest in "$ROOT"/os/config/packages-*.txt; do
  [[ -f "$manifest" ]] || { echo "Missing package manifests" >&2; exit 1; }
  awk 'NF && $1 !~ /^#/ { if ($1 !~ /^[a-z0-9][a-z0-9+.-]+$/) { print "Invalid package token: " $1 > "/dev/stderr"; bad=1 } if (seen[$1]++) { print "Duplicate package: " $1 > "/dev/stderr"; bad=1 } count++ } END { if (!count) { print "Empty package manifest: " FILENAME > "/dev/stderr"; bad=1 } exit bad }' "$manifest"
done
for script in "$ROOT"/os/scripts/*.sh; do bash -n "$script"; done
grep -q '^suite=noble$' "$ROOT/os/config/rootfs.lock"
grep -q '^snapshot=' "$ROOT/os/config/rootfs.lock"
grep -q '^linux-image-generic$' "$ROOT/os/config/packages-common.txt"
grep -q '^grub-efi-amd64-bin$' "$ROOT/os/config/packages-common.txt"
echo "PASS: OS manifests, locked rootfs inputs, kernel and bootloader packages, and shell scripts are valid"
