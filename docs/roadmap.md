# NoEmolaturOS delivery roadmap

This roadmap separates verified outputs from planned capabilities. A stage is complete only when its exit criteria and automated tests pass; documentation alone is not implementation.

## Stage 1 — Architecture and engineering foundation
- Define the independent-distribution boundary and host/target separation.
- Record system layers, package-format boundaries, safety rules and quality gates.
- Establish reproducible build configuration and isolated rootfs assembly.
- Validate scripts and build a standalone target rootfs in CI.
- Preserve the existing Qt/C++ desktop-shell prototype.
**Exit criteria:** architecture and decisions are documented; configuration and shell checks pass; CI builds, verifies, packages and uploads a target rootfs artifact. Local Linux verification is tracked separately.

## Stage 2 — Build factory hardening
Pin package inputs and tool versions; add manifest/provenance, cache-aware operation, deterministic cleanup, diagnostics and checksums. Test clean and incremental builds without touching host system files.

## Stage 3 — Bootable target
Select kernel, init, firmware and bootloader; assemble a live image (UEFI first); boot in QEMU; test shutdown, reboot, storage, networking and device discovery.

## Stage 4 — MMD Universal App Engine
- Detect native Linux, AppImage, DEB, RPM, Flatpak, Snap, Windows EXE/MSI and Android APK formats.
- Ask or confirm the target OS before download/install when needed: Linux, Windows, Android or unsupported macOS.
- Select runtimes only when their executables/configuration are present.
- Produce structured dependency, install, launch and removal plans without shell interpolation.
- Use isolated Wine/Proton prefixes; scope Windows API identity to the prefix, never the host.
- Qualify Windows Steam client behavior separately from Linux Steam + Proton.
- Report unsupported combinations honestly.
**Exit criteria:** deterministic detection/runtime tests pass; target selection and plan review work; sandbox and prefix-boundary tests pass; app-specific compatibility claims have repeatable evidence.

## Stage 5 — Package management
Deliver native APT/dpkg workflows. Design RPM/DNF compatibility in a distinct root/prefix with explicit runtime boundaries. Test install, upgrade, dependencies, removal and rollback.

## Stage 6 — Desktop platform
Integrate display manager, graphical session, compositor, graphics/audio/network services and the existing Qt/C++ shell. Add session tests and hardware requirements.

## Stage 7 — Installer and standalone ISO
Build a live ISO and installer for blank storage, including partitioning, bootloader, user creation, localization and recovery. Test in disposable QEMU disks.

## Stage 8 — Release qualification and security
Implement and test the layered security requirements in `docs/security-model.md): verified boot, signed updates, protected base system, app sandboxing, privilege separation, firewall defaults, encrypted installation/recovery, supply-chain provenance and security regression gates. Publish a control matrix; do not claim unimplemented protections.

## Verified baseline
GitHub Actions has assembled and verified an Ubuntu Noble amd64 bootstrap rootfs. This proves the bootstrap rootfs pipeline only; it is not a complete OS, desktop, installer, universal compatibility layer or security certification.
