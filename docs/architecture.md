# Win-To-Linux architecture

## Product boundary
Win-To-Linux is an independently bootable and installable Linux distribution. The Ubuntu VM is a development/build host only. A released ISO must boot on supported x86_64 hardware without an existing Linux installation.

## Build and runtime separation
The build factory runs in an isolated workspace and creates a target root filesystem from declared suite, architecture, repositories, package manifest and configuration. It must never copy the host's `/usr`, `/lib`, `/etc` or `/var` into the target image. Host tools are build dependencies, not runtime dependencies. The initial bootstrap target is Ubuntu Noble (24.04) amd64; this does not make the final product dependent on the host installation.

## System layers
1. **Build factory:** configuration validation, dependency checks, rootfs assembly, verification, artifact packaging and provenance.
2. **Base system:** target kernel, init/services, core utilities, firmware, filesystem and networking stack.
3. **Boot and installation:** UEFI/BIOS evaluation, bootloader, live environment, installer and installation to blank storage.
4. **Desktop platform:** display manager/session, compositor, graphics/audio/network integration and desktop services. The existing Qt/C++ shell is a UI component, not the OS itself.
5. **Package platform:** native APT/dpkg for DEB. RPM/DNF must use a separately managed compatible root/prefix/runtime; arbitrary RPM payloads are not mixed into the Debian root.
6. **MMD Universal App Engine:** detects package/application formats, selects a compatible runtime, resolves dependencies, manages install/update/remove and integrates launchers. It does not promise universal compatibility.
7. **Optional compatibility runtimes:** Wine/Proton for selected Windows software and Android container/runtime integration such as Waydroid, subject to hardware, kernel and licensing constraints.

## Safety boundaries
Build and test commands must not replace or modify the active host kernel, bootloader/GRUB, display manager, compositor, login session or desktop configuration. Rootfs/image work stays isolated; destructive installation tests use disposable virtual disks.

## Build contract and quality gates
Every build declares suite, architecture, mirror/snapshot, package manifest and tool versions. Scripts validate configuration, verify package metadata and preserve diagnostic logs. Quality gates: shell/static validation; rootfs and package database verification; artifact integrity; QEMU boot tests; blank-disk installer tests; documented real-hardware qualification.

## Repository map
- `os/`: distribution build factory and target OS implementation.
- `src/`: existing Qt/C++ desktop-shell prototype.
- `packaging/`: package and distribution integration metadata.
- `scripts/`, `tests/`: automation and validation.
- `docs/`: architecture, roadmap and design decisions.

A successful rootfs archive is an intermediate artifact, not a bootable installer ISO.