# Stage 2 — reproducible root filesystem factory

The factory builds a target root filesystem in `os/out/rootfs` using mmdebstrap. It does not copy files from the build host and never writes to the host's `/usr`, `/etc`, `/lib`, bootloader, kernel, display manager or active desktop session.

## Locked inputs

- Ubuntu Noble suite and the repository snapshot in `os/config/rootfs.lock`.
- Explicit architecture, repository components and package manifests.
- The package database and exact resolved package versions are recorded inside the target at `/var/lib/win-to-linux/package-manifest.tsv`.
- Build provenance is recorded at `/var/lib/win-to-linux/build-manifest.json`.

Set `WTL_SUITE`, `WTL_ARCH`, `WTL_SNAPSHOT`, and optionally `WTL_MIRROR` to build a different locked target. Snapshot timestamps use `YYYYMMDDTHHMMSSZ`.

## Build and verify

Run on a Debian/Ubuntu build host with mmdebstrap installed:

```sh
sudo apt-get update
sudo apt-get install -y mmdebstrap ca-certificates
sudo env WTL_SUITE=noble WTL_ARCH=amd64 WTL_SNAPSHOT=20261201T000000Z bash ./os/scripts/build-rootfs.sh
bash ./os/scripts/test-rootfs.sh os/out/rootfs
```

The build host is a tool provider only. The generated rootfs is the target OS filesystem and is suitable for the next kernel/boot and image stages; it is not yet a bootable ISO.

The builder refuses to overwrite an existing rootfs. Move an old output aside explicitly before rebuilding. The installer will later populate target-specific fstab, machine identity, users, bootloader and hardware configuration.

## Artifact

The CI workflow creates a normalized tar archive with sorted paths, numeric root ownership and a fixed mtime derived from the repository snapshot. Keep the rootfs archive and its build manifest together for release auditing.
