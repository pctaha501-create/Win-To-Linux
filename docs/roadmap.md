# Win-To-Linux delivery roadmap
This roadmap separates verified outputs from planned capabilities. A CI-built rootfs is not a complete OS or installer.
## Stage 1 — Architecture and engineering foundation
- Define independent-distribution boundary and host/target separation.
- Record system layers, package-format boundaries, safety rules and quality gates.
- Establish reproducible build configuration and isolated rootfs assembly.
- Validate scripts and build a standalone target rootfs in CI.
- Preserve the existing Qt/C++ shell prototype.
**Exit criteria:** architecture and decisions are documented; configuration and shell checks pass; CI builds, verifies, packages and uploads a target rootfs artifact. Local Linux verification is tracked separately.
## Stage 2 — Build factory hardening
Pin package inputs and tool versions; add manifest/provenance, cache-aware operation, deterministic cleanup, diagnostics and checksums. Test clean and incremental builds without touching host system files.
## Stage 3 — Bootable target
Select kernel, init, firmware and bootloader; assemble a live image (UEFI first); boot in QEMU; test shutdown, reboot, storage, networking and device discovery.
## Stage 4 — MMD Universal App Engine
- Detect native Linux, AppImage, DEB, RPM, Flatpak, Snap, Windows EXE/MSI, Android APK, shell, Python and Java formats.
- Select runtimes only when their executables/configuration are present.
- Produce structured dependency, launch, install and removal plans without shell interpolation.
- Use isolated Wine prefixes; allow Proton only with an explicitly configured compatibility-data directory.
- Add conditional Waydroid support and report unsupported combinations honestly.
**Exit criteria:** deterministic detection/runtime tests pass; supported plans are safe and argument-separated; missing dependencies are reported; runtimes are tested in disposable environments. Process launch alone is not proof of compatibility.
## Stage 5 — Package management
Deliver native APT/dpkg workflows. Design RPM/DNF compatibility in a distinct root/prefix with explicit runtime boundaries. Test install, upgrade, dependencies, removal and rollback.
## Stage 6 — Desktop platform
Integrate display manager, graphical session, compositor, graphics/audio/network services and the existing Qt/C++ shell. Add session tests and hardware requirements.
## Stage 7 — Installer and standalone ISO
Build a live ISO and installer for blank storage, including partitioning, bootloader, user creation, localization and recovery. Test in disposable QEMU disks.
## Stage 8 — Release qualification
Run boot/install/upgrade/regression suites; publish hardware support, limitations, checksums and release notes. Require real-hardware testing before stable release.
## Verified baseline
GitHub Actions has assembled and verified an Ubuntu Noble amd64 rootfs. This proves the bootstrap rootfs pipeline only—not a bootable kernel/ISO, desktop, installer, RPM integration or Windows/Android compatibility.
