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
qemu-img check "$IMAGE"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
cp "$VARS_TEMPLATE" "$TMP/OVMF_VARS.fd"
set +e
timeout --signal=TERM 120s qemu-system-x86_64 \
  -machine q35,accel=tcg -cpu max -m 2048 -smp 2 \
  -drive if=pflash,format=raw,unit=0,readonly=on,file="$CODE" \
  -drive if=pflash,format=raw,unit=1,file="$TMP/OVMF_VARS.fd" \
  -drive "file=$IMAGE,format=qcow2,if=ide" \
  -netdev user,id=net0 -device e1000,netdev=net0 \
  -display none -serial stdio -monitor none -no-reboot \
  >"$LOG" 2>&1
status=$?
set -e
cat "$LOG"
NORMALIZED_LOG="$(mktemp)"
trap 'rm -rf "$TMP"; rm -f "$NORMALIZED_LOG"' EXIT
sed -E 's/\x1B\[[0-?]*[ -/]*[@-~]//g; s/\x1B\][^\x07]*\x07//g' "$LOG" | tr '\r' '\n' > "$NORMALIZED_LOG"
if [[ "$status" -ne 0 && "$status" -ne 124 && "$status" -ne 143 ]]; then
  echo "UEFI QEMU exited unexpectedly with status $status" >&2
  exit "$status"
fi
if grep -Eiq 'Kernel panic|VFS: Unable to mount root fs|You are in emergency mode|Failed to mount .*root|dracut.*emergency' "$NORMALIZED_LOG"; then
  echo "UEFI boot reached a fatal kernel or root-filesystem error" >&2
  exit 1
fi
grep -Eiq 'Linux version [0-9]' "$NORMALIZED_LOG" || { echo "UEFI: kernel did not start" >&2; exit 1; }
grep -Eiq 'systemd\[1\]:' "$NORMALIZED_LOG" || { echo "UEFI: systemd PID 1 did not start" >&2; exit 1; }
grep -Eiq 'Reached target[[:space:]].*(graphical|multi-user)\.target([[:space:]]|$)' "$NORMALIZED_LOG" || {
  echo "UEFI: systemd did not reach graphical.target or multi-user.target" >&2
  exit 1
}
grep -Eiq 'Started Serial Getty on ttyS0|login:' "$NORMALIZED_LOG" || {
  echo "UEFI: serial login service did not start" >&2; exit 1;
}
grep -Eiq 'e1000|Intel.*PRO/1000' "$NORMALIZED_LOG" || { echo "UEFI: kernel did not detect the QEMU e1000 network device" >&2; exit 1; }
echo "PASS: OVMF UEFI boot reached systemd, started serial login, and detected the e1000 network device"
