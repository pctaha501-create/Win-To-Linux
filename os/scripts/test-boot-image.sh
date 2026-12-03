#!/usr/bin/env bash
set -Eeuo pipefail
IMAGE="${1:?usage: test-boot-image.sh IMAGE.qcow2}"
LOG="${2:-${IMAGE}.boot.log}"
command -v qemu-system-x86_64 >/dev/null 2>&1 || { echo "qemu-system-x86_64 is required" >&2; exit 1; }
command -v qemu-img >/dev/null 2>&1 || { echo "qemu-img is required" >&2; exit 1; }
[[ -s "$IMAGE" ]] || { echo "boot image missing: $IMAGE" >&2; exit 1; }
qemu-img check "$IMAGE"
set +e
timeout --signal=TERM 120s qemu-system-x86_64 \
  -machine accel=tcg -cpu max -m 2048 -smp 2 \
  -drive "file=$IMAGE,format=qcow2,if=ide" \
  -display none -serial stdio -monitor none -no-reboot \
  >"$LOG" 2>&1
status=$?
set -e
cat "$LOG"
NORMALIZED_LOG="$(mktemp)"
trap 'rm -f "$NORMALIZED_LOG"' EXIT
# Remove ANSI color/control sequences before matching boot milestones.
sed -E 's/\x1B\[[0-9;?]*[ -/]*[@-~]//g' "$LOG" > "$NORMALIZED_LOG"
if [[ "$status" -ne 0 && "$status" -ne 124 && "$status" -ne 143 ]]; then
  echo "QEMU exited unexpectedly with status $status" >&2
  exit "$status"
fi
if grep -Eiq 'Kernel panic|VFS: Unable to mount root fs|You are in emergency mode|Failed to mount .*root|dracut.*emergency' "$NORMALIZED_LOG"; then
  echo "BIOS boot reached a fatal kernel or root-filesystem error" >&2
  exit 1
fi
grep -Eiq 'Linux version [0-9]' "$NORMALIZED_LOG" || { echo "BIOS: kernel did not start" >&2; exit 1; }
grep -Eiq 'systemd\[1\].*(systemd|running in system mode)|systemd\[1\]:' "$NORMALIZED_LOG" || { echo "BIOS: systemd PID 1 did not start" >&2; exit 1; }
grep -Eiq 'Reached target (Multi-User System|Graphical Interface|Basic System)' "$NORMALIZED_LOG" || {
  echo "BIOS: systemd did not reach a normal boot target" >&2; exit 1;
}
grep -Eiq 'Started Serial Getty on ttyS0|login:' "$NORMALIZED_LOG" || {
  echo "BIOS: serial login service did not start" >&2; exit 1;
}
echo "PASS: BIOS boot reached a normal systemd target and started serial login"
