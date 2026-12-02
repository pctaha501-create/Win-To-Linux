# Stage 3 — kernel and BIOS/UEFI bootable target disk

Stage 3 extends the standalone Noble rootfs with a distribution kernel, matching modules and firmware, initramfs-tools, and GRUB modules for legacy BIOS and UEFI. The image factory creates a GPT disk with a BIOS boot partition, EFI System Partition and ext4 root partition. The target rootfs is copied into the image; no host system directories or active boot configuration are reused.

## Build output

- `noemolaturos-noble-amd64.qcow2`: sparse 8 GiB virtual disk in compressed QCOW2 form.
- GPT: BIOS boot + FAT32 EFI System Partition + ext4 root.
- GRUB targets: `i386-pc` and `x86_64-efi`.
- Kernel and initramfs generated from packages installed inside the target root.
- Serial console enabled for automated boot diagnostics.

## Build and test

```sh
sudo apt-get install qemu-utils qemu-system-x86 ovmf grub-common grub2-common grub-pc-bin grub-efi-amd64-bin dosfstools mtools fdisk e2fsprogs
sudo bash os/scripts/build-boot-image.sh os/out/rootfs out/noemolaturos-noble-amd64.qcow2
sudo bash os/scripts/test-boot-image.sh out/noemolaturos-noble-amd64.qcow2
sudo bash os/scripts/test-uefi-boot-image.sh out/noemolaturos-noble-amd64.qcow2
```

CI runs independent QEMU TCG boots using SeaBIOS and OVMF UEFI firmware. Both tests must reach Linux userspace before the bootable disk artifact is published. The host's own GRUB, kernel, partitions, display manager and running session are never modified.

This is a bootable development disk, not yet a live ISO or installer. Stage 4 will add the graphics/desktop session; later stages will produce the installer and release ISO.
