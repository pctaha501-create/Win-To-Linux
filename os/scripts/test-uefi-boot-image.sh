#!/usr/bin/env bash
set -Eeuo pipefail
IMAGE="${1:?usage: test-uefi-boot-image.sh IMAGE.qcow2}"
LOG="${2:-${IMAGE}.uefi-boot.log}"
CODE=""
VARS_TEMPLATE=""
for candidate in /usr/share/OVMF/OVMF_CODE_4M.fd /usr/share/OVMF/OVMF_CODE.fd; do
  [[ -s "$candidate" ]] && { CODE="$candidate"; break; }
done
for candidate in /usr/share/OVMF/OVMF_VARS_4M.fd /usr/share/OVMF/OVMF_VARS.fd; do
  [[ -s "$candidate" ]] && { VARS_TEMPLATE="$candidate"; break; }
done
[[ -n "$CODE" && -n "$VARS_TEMPLATE" ]] || { echo "OVMF UEFI firmware files not found; install ovmf" >&2; exit 1; }
[[ -s "$IMAGE" ]] || { echo "boot image missing: $IMAGE" >&2; exit 1; }
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
cp "$VARS_TEMPLATE" "$TMP/OVMF_VARS.fd"
set +e
timeout --signal=TERM 100s qemu-system-x86_64 \
  -machine q35,accel=tcg -cpu max -m 2048 -smp 2 \
  -drive if=pflash,format=raw,unit=0,readonly=on,file="$CODE" \
  -drive if=pflash,format=raw,unit=1,file="$TMP/OVMF_VARS.fd" \
  -drive "file=$IMAGE,format=qcow2,if=ide" \
  -display none -serial stdio -monitor none -no-reboot \
  >"$LOG" 2>&1
status=$?
set -e
cat "$LOG"
if [[ "$status" -ne 0 && "$status" -ne 124 && "$status" -ne 143 ]]; then
  echo "UEFI QEMU exited unexpectedly with status $status" >&2
  exit "$status"
fi
grep -Eiq 'Linux version|systemd\[1\]|Reached target.*(Multi-User|Basic)|Started Serial Getty|Win-To-Linux' "$LOG" || {
  echo "UEFI firmware did not boot the target into Linux userspace" >&2
  exit 1
}
echo "PASS: OVMF UEFI booted the Win-To-Linux image and reached Linux userspace"
