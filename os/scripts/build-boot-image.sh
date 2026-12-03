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
  for p in run sys proc dev/pts dev; do mountpoint -q "$MNT/$p" && umount -lf "$MNT/$p"; done
  mountpoint -q "$MNT/boot/efi" && umount -lf "$MNT/boot/efi"
  mountpoint -q "$MNT" && umount -lf "$MNT"
  [[ -n "$LOOP" ]] && losetup -d "$LOOP"
}
trap cleanup EXIT
fail() { echo "ERROR: $*" >&2; exit 1; }

[[ "$EUID" -eq 0 ]] || fail "run as root; only the isolated image and loop device are modified"
[[ -d "$ROOTFS/etc" && -f "$ROOTFS/var/lib/dpkg/status" ]] || fail "invalid rootfs: $ROOTFS"
for tool in sfdisk losetup mkfs.ext4 mkfs.vfat mount umount mountpoint grub-install grub-mkconfig chroot qemu-img udevadm; do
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

LOOP="$(losetup --find --show --partscan "$RAW")"
udevadm settle
P2="${LOOP}p2"; P3="${LOOP}p3"
for i in {1..20}; do [[ -b "$P3" ]] && break; sleep 0.25; done
[[ -b "$P2" && -b "$P3" ]] || fail "partition devices did not appear for $LOOP"
mkfs.vfat -F 32 -n NOEMO_EFI "$P2"
mkfs.ext4 -F -L NOEMO_ROOT "$P3"
ROOT_UUID="$(blkid -s UUID -o value "$P3")"
EFI_UUID="$(blkid -s UUID -o value "$P2")"
[[ -n "$ROOT_UUID" && -n "$EFI_UUID" ]] || fail "could not read filesystem UUIDs"
mount "$P3" "$MNT"
mkdir -p "$MNT/boot/efi" "$MNT/boot/grub"
mount "$P2" "$MNT/boot/efi"
tar -C "$ROOTFS" -cpf - . | tar -C "$MNT" -xpf -
cat > "$MNT/etc/fstab" <<FSTAB
# Filesystems for this NoEmolaturOS disk image.
UUID=$ROOT_UUID / ext4 defaults,noatime 0 1
UUID=$EFI_UUID /boot/efi vfat umask=0077 0 1
FSTAB

for p in dev dev/pts proc sys run; do mkdir -p "$MNT/$p"; done
mount --rbind /dev "$MNT/dev"
mount --make-rslave "$MNT/dev"
mount --rbind /proc "$MNT/proc"
mount --make-rslave "$MNT/proc"
mount --rbind /sys "$MNT/sys"
mount --make-rslave "$MNT/sys"
mount --bind /run "$MNT/run"
mount --make-rslave "$MNT/run"

[[ -x "$MNT/usr/sbin/update-initramfs" ]] || fail "initramfs-tools missing in target rootfs"
[[ -x "$MNT/usr/sbin/grub-install" ]] || fail "grub-install missing in target rootfs"
[[ -d "$MNT/usr/lib/grub/i386-pc" ]] || fail "BIOS GRUB modules missing in target rootfs"
[[ -d "$MNT/usr/lib/grub/x86_64-efi" ]] || fail "UEFI GRUB modules missing in target rootfs"
shopt -s nullglob
kernels=("$MNT"/lib/modules/*)
(("${#kernels[@]}" > 0)) || fail "no installed kernel modules in target"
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
printf 'PASS: BIOS and UEFI bootloaders installed; kernel and initramfs present\n'

for p in run sys proc dev/pts dev; do mountpoint -q "$MNT/$p" && umount -lf "$MNT/$p"; done
umount "$MNT/boot/efi"
umount "$MNT"
losetup -d "$LOOP"; LOOP=""
qemu-img convert -c -p -f raw -O qcow2 "$RAW" "$OUTPUT"
qemu-img check "$OUTPUT"
sha256sum "$OUTPUT" > "$OUTPUT.sha256"
printf 'PASS: bootable image created: %s\n' "$OUTPUT"
