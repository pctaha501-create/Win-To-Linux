#!/usr/bin/env bash
set -Eeuo pipefail
IMAGE="${1:?usage: test-boot-image.sh IMAGE.qcow2}"
LOG="${2:-${IMAGE}.boot.log}"
command -v qemu-system-x86_64 >/dev/null 2>&1 || { echo "qemu-system-x86_64 is required" >&2; exit 1; }
[[ -s "$IMAGE" ]] || { echo "boot image missing: $IMAGE" >&2; exit 1; }
set +e
timeout --signal=TERM 100s qemu-system-x86_64 \
  -machine accel=tcg -cpu max -m 2048 -smp 2 \
  -drive "file=$IMAGE,format=qcow2,if=ide" \
  -display none -serial stdio -monitor none -no-reboot \
  >"$LOG" 2>&1
status=$?
set -e
cat "$LOG"
if [[ "$status" -ne 0 && "$status" -ne 124 && "$status" -ne 143 ]]; then
  echo "QEMU exited unexpectedly with status $status" >&2
  exit "$status"
fi
grep -Eiq 'Linux version|systemd\[1\]|Reached target.*(Multi-User|Basic)|Started Serial Getty|NoEmolaturOS' "$LOG" || {
  echo "QEMU did not reach a recognizable Linux userspace boot milestone" >&2
  exit 1
}
echo "PASS: QEMU booted the NoEmolaturOS image and reached Linux userspace"
