# NoEmolaturOS security architecture

**Status: target security specification.** This document defines requirements; it does not claim that every control is implemented or enabled in the current build. A release may claim a control only after its implementation and tests are present.

## Security objective and threat model

Protect the host OS, user data, credentials, boot chain, package database and running applications against malicious downloads, compromised applications, untrusted repositories, local privilege escalation, network attacks and accidental destructive actions. Assume an application can be malicious even when its installer looks legitimate. No operating system can promise that intrusion is impossible; the goal is layered prevention, containment, detection and recovery.

## Required defense layers

### 1. Verified boot and platform integrity
- Support UEFI Secure Boot with a documented trust chain: firmware -> signed shim/bootloader -> signed kernel and initramfs/UKI.
- Reject unsigned or revoked boot components when Secure Boot enforcement is enabled. Document key ownership, enrollment, rotation and recovery.
- Enable kernel lockdown and module-signature enforcement under Secure Boot; do not silently load unsigned out-of-tree modules.
- Keep BIOS/legacy boot as a compatibility path, but do not describe it as equivalent to Secure Boot.

### 2. Protected base system and safe updates
- Keep the system base read-only or immutable during normal operation wherever practical; keep mutable state in explicit data locations.
- Install updates as verified transactions. Verify repository metadata signatures, package signatures where supported, hashes and version constraints before installation.
- Never accept an unsigned package merely because its checksum is present. A checksum proves integrity relative to a value; a trusted signature establishes who authorized it.
- Support atomic update/rollback or a tested recovery path. Prevent silent downgrade to vulnerable versions; require an explicit recovery policy for rollback.
- Separate build-host files from the target root filesystem and produce SBOM, build provenance and release checksums.

### 3. Application isolation by default
- Run desktop applications as the logged-in user, never as root.
- Launch applications in per-app sandboxes using Linux namespaces, seccomp and AppArmor (enforcing mode); use cgroups for resource limits. Add Landlock where supported as defense in depth, not as the only boundary.
- Deny broad access to the home directory, devices, microphone, camera, removable media and sensitive paths by default. Grant access through explicit, revocable desktop portals.
- Give each Windows compatibility prefix its own isolated files, registry and permissions. Do not mount the whole host filesystem into a Windows prefix.
- Validate canonical paths, reject traversal and unsafe symlinks, and keep executable paths and argument arrays separate. Never evaluate installer-provided shell strings.
- Network access must be an explicit sandbox capability that can be restricted per application. Show the user which sensitive permissions an application requests.

### 4. Privilege separation and access control
- Keep the desktop shell, app store, download manager and compatibility runtimes unprivileged.
- Use a small, auditable privileged helper for narrowly defined operations. Every privileged action requires an explicit PolicyKit authorization and a typed request; never expose arbitrary command execution through the helper.
- Apply least privilege to system services, file permissions, capabilities and device access. Disable unnecessary services and remote-login services by default.
- Log security-relevant authorization, package and policy changes without recording passwords, tokens or private application data.

### 5. Network and data protection
- Enable a host firewall with unsolicited inbound traffic denied by default; expose a service only after the user enables it.
- Use authenticated TLS for network downloads and signed repository metadata; reject certificate errors rather than silently falling back to insecure transport.
- Offer LUKS2 full-disk encryption during installation, with clear recovery-key handling. TPM-backed unlock may be optional and must retain a documented recovery path.
- Store credentials in a system secret service, not in plaintext configuration files or logs.

### 6. Supply-chain and update security
- Use a small set of trusted, explicitly configured repositories. Show publisher, source, version, architecture, signature state and requested permissions before installation.
- Verify signatures and hashes before unpacking or running installers. Reject tampered, unsigned or revoked system packages by default.
- Generate an SBOM and provenance record for release artifacts; pin build inputs and tool versions; test reproducible builds where feasible.
- Provide security updates promptly and publish supported-version and end-of-life policy.

## Universal App Engine security contract

- Inspecting a file must never execute it.
- An install plan is data only. Require user confirmation before download, installation, permission grants or first launch.
- Treat Windows EXE/MSI and Android APK files as untrusted code. Use disposable or per-app isolated environments for unknown publishers.
- Do not automatically grant administrator/root privileges to Windows installers. If an installer requests elevation, explain the exact scope and ask separately.
- Compatibility runtimes must not weaken host security controls or modify the host OS identity.
- Imported app manifests and compatibility profiles are declarative data; never execute arbitrary hooks from them.

## Release security gates

A security feature is not complete because a config file exists. CI and release qualification must test, as applicable:

1. Secure Boot signature acceptance and rejection of altered/unsigned boot artifacts.
2. Package signature, hash, revoked-key and downgrade handling.
3. Sandbox denial of unauthorized home, device, IPC and network access.
4. AppArmor enforcing status and seccomp policy actually applied to launched processes.
5. Path traversal, symlink escape, malformed archive, archive-bomb and installer-parser tests.
6. Privilege boundary tests proving ordinary apps cannot invoke arbitrary privileged commands.
7. Firewall defaults and service exposure.
8. Encrypted install, recovery-key and rollback/recovery workflows.
9. Security update verification and rollback behavior.
10. Fuzzing of package metadata, archive parsing, app manifests and privileged request interfaces.

Publish a control matrix showing **implemented**, **tested**, **not yet implemented** and **not applicable**. Do not advertise a control as enabled until a test proves it is active in the shipped image.
