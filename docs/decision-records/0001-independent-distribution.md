# ADR 0001: Build an independent Linux distribution

- **Status:** Accepted
- **Date:** 2026-12-01

## Context
The project must boot and install on blank hardware. Ubuntu VM is a development host, not a runtime dependency. The repository has an existing Qt/C++ shell prototype that must be preserved without confusing it with the OS itself.

## Decision
Build the target in an isolated rootfs/image workspace from declared package inputs. Use Ubuntu Noble amd64 as the initial bootstrap target, while keeping host and target filesystems separate. Never copy host core system directories wholesale.

Use APT/dpkg natively for the initial Debian-family base. Provide RPM/DNF only through a separately managed compatible root/prefix/runtime. Route Windows and Android apps through optional explicit compatibility backends selected by a universal app orchestration layer.

Deliver incrementally: verified rootfs, bootable live image, desktop, package workflows, app engine, installer and release qualification.

## Consequences
CI/local builds can use Ubuntu as a tool host without requiring Ubuntu on final machines. Build outputs are auditable. RPM and Debian payloads are not interchangeable. Compatibility depends on app, runtime, kernel, hardware and licensing. Rootfs success is an intermediate milestone, not a finished OS.

## Safety
Keep rootfs/image work isolated. Routine development must not modify host bootloader, kernel, display manager, compositor or active login session. Destructive tests use disposable virtual disks.