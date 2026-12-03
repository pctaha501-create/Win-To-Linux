#!/usr/bin/env bash
set -Eeuo pipefail

ROOTFS="${1:?usage: build-boot-image.sh ROOTFS_DIR OUTPUT.qcow2}"
OUTPUT="${2:?usage: build-boot-image.sh ROOTFS_DIR OUTPUT.qcow2}"
DISK_SIZE="${WTL_DISK_SIZE:-8G}"
WORK="${WTL_BOOT_WORK:-$(dirname "$OUTPUT")/noemolaturos-boot-work}"
RAW="$WORK/noemolaturos.raw"
MNT="$WORK/mnt"
LOOP=""
cleanup() {
  set +e
  # Never lazy-unmount filesystems that will be checked with e2fsck.
  for p in run sys proc dev/pts dev; do
    mountpoint -q "$MNT/$p" && umount "$MNT/$p"
  done
  mountpoint -q "$MNT/boot/efi" && umount "$MNT/boot/efi"
  mountpoint -q "$MNT" && umount "$MNT"
  [[ -n "$LOOP" ]] && losetup -d "$LOOP"
}
trap cleanup EXIT
fail() { echo "ERROR: $*" >&2; exit 1; }

[[ "$EUID" -eq 0 ]] || fail "run as root; only the isolated image and loop device are modified"
[[ -d "$ROOTFS/etc" && -f "$ROOTFS/var/lib/dpkg/status" ]] || fail "invalid rootfs: $ROOTFS"
for tool in sfdisk losetup mkfs.ext4 mkfs.vfat mount umount mountpoint grub-install grub-mkconfig chroot qemu-img udevadm blkid e2fsck fsck.vfat; do
  command -v "$tool" >/dev/null 2>&1 || fail "missing build tool: $tool"
done
[[ ! -e "$OUTPUT" ]] || fail "refusing to overwrite output: $OUTPUT"
mkdir -p "$WORK" "$(dirname "$OUTPUT")" "$MNT"
truncate -s "$DISK_SIZE" "$RAW"
sfdisk "$RAW" <<'PARTITIONS'
label: gpt
unit: sectors
first-lba: 2048
start=2048, size=2048, type=21686148-6449-6E6F-744E-656564454649
start=4096, size=1048576, type=U
start=1052672, type=L
PARTITIONS
sfdisk --verify "$RAW" || fail "GPT partition table verification failed"

LOOP="$(losetup --find --show --partscan "$RAW")"
udevadm settle
P1="${LOOP}p1"; P2="${LOOP}p2"; P3="${LOOP}p3"
for i in {1..20}; do [[ -b "$P3" ]] && break; sleep 0.25; done
[[ -b "$P1" && -b "$P2" && -b "$P3" ]] || fail "partition devices did not appear for $LOOP"
mkfs.vfat -F 32 -n NOEMO_EFI "$P2"
mkfs.ext4 -F -L NOEMO_ROOT "$P3"
ROOT_UUID="$(blkid -s UUID -o value "$P3")"
EFI_UUID="$(blkid -s UUID -o value "$P2")"
[[ -n "$ROOT_UUID" && -n "$EFI_UUID" ]] || fail "could not read filesystem UUIDs"
[[ "$(blkid -s TYPE -o value "$P2")" == vfat ]] || fail "EFI partition is not FAT"
[[ "$(blkid -s TYPE -o value "$P3")" == ext4 ]] || fail "root partition is not ext4"
mount "$P3" "$MNT"
mkdir -p "$MNT/boot/efi" "$MNT/boot/grub"
mount "$P2" "$MNT/boot/efi"
tar -C "$ROOTFS" -cpf - . | tar -C "$MNT" -xpf -
cat > "$MNT/etc/fstab" <<FSTAB
# Filesystems for this NoEmolaturOS disk image.
UUID=$ROOT_UUID / ext4 defaults,noatime 0 1
UUID=$EFI_UUID /boot/efi vfat umask=0077 0 2
FSTAB

for p in dev dev/pts proc sys run; do mkdir -p "$MNT/$p"; done
# Use non-recursive bind mounts so host submounts cannot keep the
# target filesystem busy after the chroot is finished.
mount --bind /dev "$MNT/dev"
mount --bind /dev/pts "$MNT/dev/pts"
mount --bind /proc "$MNT/proc"
mount --bind /sys "$MNT/sys"
mount --bind /run "$MNT/run"

[[ -x "$MNT/usr/sbin/update-initramfs" ]] || fail "initramfs-tools missing in target rootfs"
[[ -x "$MNT/usr/sbin/grub-install" ]] || fail "grub-install missing in target rootfs"
[[ -d "$MNT/usr/lib/grub/i386-pc" ]] || fail "BIOS GRUB modules missing in target rootfs"
[[ -d "$MNT/usr/lib/grub/x86_64-efi" ]] || fail "UEFI GRUB modules missing in target rootfs"
shopt -s nullglob
kernels=("$MNT"/lib/modules/*)
(( "${#kernels[@]}" > 0 )) || fail "no installed kernel modules in target"
for module_dir in "${kernels[@]}"; do
  version="$(basename "$module_dir")"
  if [[ -e "$MNT/boot/initrd.img-$version" ]]; then
    chroot "$MNT" update-initramfs -u -k "$version"
  else
    chroot "$MNT" update-initramfs -c -k "$version"
  fi
done
printf '\nGRUB_TERMINAL=console\nGRUB_CMDLINE_LINUX_DEFAULT="console=tty0 console=ttyS0,115200n8"\n' >> "$MNT/etc/default/grub"
mkdir -p "$MNT/boot/grub"
chroot "$MNT" grub-mkconfig -o /boot/grub/grub.cfg
chroot "$MNT" grub-install --target=i386-pc --recheck "$LOOP"
chroot "$MNT" grub-install --target=x86_64-efi --efi-directory=/boot/efi --boot-directory=/boot --removable --no-nvram
chroot "$MNT" systemctl --root=/ set-default graphical.target
chroot "$MNT" systemctl --root=/ enable serial-getty@ttyS0.service
printf 'NoEmolaturOS 0.2\n' > "$MNT/etc/issue"

# Verify the actual disk contents before publishing the image. QEMU boot tests
# alone do not prove that the GPT, filesystem UUIDs, GRUB payloads and initramfs
# all agree with each other.
grep -Fqx "UUID=$ROOT_UUID / ext4 defaults,noatime 0 1" "$MNT/etc/fstab" || fail "root UUID is not correctly recorded in fstab"
grep -Fqx "UUID=$EFI_UUID /boot/efi vfat umask=0077 0 2" "$MNT/etc/fstab" || fail "EFI UUID is not correctly recorded in fstab"
[[ -s "$MNT/boot/grub/grub.cfg" ]] || fail "generated GRUB configuration is empty"
grep -Fq "$ROOT_UUID" "$MNT/boot/grub/grub.cfg" || fail "GRUB configuration does not reference the root filesystem UUID"
grep -Eq '^[[:space:]]*linux[[:space:]]' "$MNT/boot/grub/grub.cfg" || fail "GRUB configuration has no Linux boot entry"
grep -Eq '^[[:space:]]*initrd[[:space:]]' "$MNT/boot/grub/grub.cfg" || fail "GRUB configuration has no initramfs entry"
[[ -s "$MNT/boot/grub/i386-pc/core.img" ]] || fail "BIOS GRUB core image is missing"
[[ -s "$MNT/boot/efi/EFI/BOOT/BOOTX64.EFI" ]] || fail "UEFI removable-media bootloader is missing"
for module_dir in "${kernels[@]}"; do
  version="$(basename "$module_dir")"
  [[ -s "$MNT/boot/vmlinuz-$version" ]] || fail "kernel image missing for $version"
  [[ -s "$MNT/boot/initrd.img-$version" ]] || fail "matching initramfs missing for $version"
  [[ -d "$MNT/lib/modules/$version" ]] || fail "matching modules missing for $version"
done
# Query GPT type GUIDs directly; do not parse version-dependent dump formatting.
BIOS_TYPE="$(sfdisk --part-type "$LOOP" 1 | tr '[:upper:]' '[:lower:]')"
EFI_TYPE="$(sfdisk --part-type "$LOOP" 2 | tr '[:upper:]' '[:lower:]')"
[[ "$BIOS_TYPE" == "21686148-6449-6e6f-744e-656564454649" ]] || fail "GPT BIOS boot partition type is incorrect: $BIOS_TYPE"
[[ "$EFI_TYPE" == "c12a7328-f81f-11d2-ba4b-00a0c93ec93b" ]] || fail "GPT EFI System partition type is incorrect: $EFI_TYPE"
# util-linux may print the GPT EFI type as its alias or canonical GUID.

echo "PASS: GPT, UUID fstab, ext4 root, FAT EFI, BIOS GRUB, UEFI fallback loader, kernel and initramfs verified"

sync
for p in run sys proc dev/pts dev; do
  mountpoint -q "$MNT/$p" && umount "$MNT/$p" || {
    mountpoint -q "$MNT/$p" && fail "could not cleanly unmount $MNT/$p"
  }
done
umount "$MNT/boot/efi" || fail "could not cleanly unmount EFI filesystem"
umount "$MNT" || fail "could not cleanly unmount root filesystem"
sync
# Repair only errors that e2fsck can safely fix automatically, then require
# a second read-only pass to report a fully clean filesystem before packaging.
e2fsck -f -p "$P3" || {
  status=$?
  [[ "$status" -eq 1 ]] || fail "root ext4 filesystem repair failed (e2fsck status $status)"
}
e2fsck -f -n "$P3" || fail "root ext4 filesystem integrity check failed"
fsck.vfat -n "$P2" || fail "EFI FAT filesystem integrity check failed"
losetup -d "$LOOP"; LOOP=""
qemu-img convert -c -p -f raw -O qcow2 "$RAW" "$OUTPUT"
qemu-img check "$OUTPUT"
sha256sum "$OUTPUT" > "$OUTPUT.sha256"
sha256sum -c "$OUTPUT.sha256"
printf 'PASS: bootable image created and checksummed: %s\n' "$OUTPUT"
