# Universal App Engine and target operating-system selection

## Purpose
The Universal App Engine identifies an application package, asks for the intended target when it is ambiguous, chooses a compatible execution environment and presents a reviewable install plan. Detection is not execution. A successful process start is not proof of application compatibility.

The user experience should make compatibility technology effectively invisible: users install and launch applications from the normal desktop UI without needing to understand Wine, Proton, prefixes, containers or runtime configuration. This is an integration and usability goal, not a claim that foreign operating-system APIs run natively.

## Seamless, low-overhead experience

- Present installed applications in the same launcher, taskbar, file manager and notification system as native apps.
- Launch the selected app directly from its icon; manage runtime selection, prefix creation, dependencies, updates and troubleshooting automatically where safe.
- Do not require a full virtual machine or full guest operating system for ordinary Windows application compatibility. Prefer lightweight API compatibility layers and native host integration.
- Start compatibility components on demand. Do not keep per-app runtimes or background services resident when no application needs them.
- Reuse a compatible runtime installation and shared read-only components where safe, while keeping per-app writable prefixes and permissions isolated by default.
- Cache validated dependencies and shader compilation results where appropriate; provide bounded cache cleanup and avoid unbounded disk or memory growth.
- Apply CPU, memory, process and I/O controls so a compatibility runtime cannot starve the desktop. Resource limits must not silently break games; expose sensible profiles and diagnostics.
- Integrate window decorations, display scaling, audio, clipboard, file dialogs, notifications and controller input with the desktop, using explicit permission boundaries.
- Never hide meaningful security prompts, unsupported-runtime warnings or permission requests merely to make the experience look native.
- Keep host identity truthful. A compatibility environment may expose the Windows APIs and version it implements to an application, but must not falsify the host OS globally.

The design target is low overhead relative to a full virtual machine, not zero overhead. Runtime and game performance must be measured against native Linux and a clearly stated reference configuration.

## Target selection experience

When a user opens an installer or chooses an application download, show a simple target selector:

- **Linux** — native Linux packages and supported Linux application formats.
- **Windows** — Windows EXE/MSI applications inside an isolated Wine/Proton-compatible environment.
- **Android** — APK applications only when a supported Android runtime such as Waydroid is installed and the hardware/session supports it.
- **macOS** — identify and explain the package, but mark execution unsupported unless a separately qualified and legally distributable compatibility solution exists.

If the file format makes the target unambiguous (for example, an EXE or APK), preselect the likely target but still show it before installation. If the user is choosing a download from a vendor website or catalog, the selector must be able to request the vendor's Windows/Linux/Android download rather than relying solely on the host browser's user-agent. Never silently substitute a different OS build.

Before proceeding, show:
- application and publisher identity, source URL/repository and version;
- detected package format, target OS and CPU architecture;
- selected runtime and its version;
- signature/hash verification result and trust state;
- required dependencies, disk use and requested permissions;
- whether the app will run sandboxed and what host resources it can access.

Require explicit confirmation for installation and separate confirmation for elevated privileges or sensitive permissions. Unknown or invalid formats must fail closed with an explanation.

## Windows target and OS identity

Selecting **Windows** means creating or selecting an isolated Windows compatibility environment (Wine/Proton prefix), not converting or spoofing the NoEmolaturOS host.

- Keep each app or deliberately grouped set of apps in a separate prefix by default.
- Configure the Windows API compatibility version inside that prefix and report the exact Wine/Proton version and prefix architecture.
- Keep Windows C: drive mappings inside the prefix. Do not expose the host root or the user's complete home directory by default.
- Use a Windows runtime only when the required executable and dependencies are installed and the selected compatibility profile is explicitly supported.
- Do not claim that Wine is Windows or that every Windows program will work. Drivers, kernel anti-cheat, DRM and some launchers may remain incompatible.

### Steam example

For a user who explicitly chooses the **Windows** target, the intended route is the Windows Steam client running inside a dedicated Windows compatibility prefix. Steam then queries the Windows APIs provided by that compatibility environment. This is different from changing the host's Linux identity or merely changing a browser user-agent.

Steam may detect Wine/Proton, reject unsupported configurations, or restrict particular games and anti-cheat systems. This route therefore needs separate, app-specific qualification. The native Linux Steam client with Proton remains a separate supported route for running Windows games where Steam supports it; it does not mean the Steam client itself is the Windows build.

## Other targets

- **Linux:** use the active native package backend. DEB/APT belongs to the Debian/Ubuntu target; RPM/DNF must use a separately managed compatible root/prefix and must never be unpacked into the DEB system root.
- **Android:** require a configured Android runtime and check kernel, graphics, session and hardware prerequisites. APK inspection alone does not establish that it can run.
- **macOS:** do not promise native macOS app execution on Linux. Show a clear unsupported status unless a future runtime is separately validated and legally distributable.

## Safety and implementation invariants

- Inspection never executes the selected file.
- No shell interpolation; invoke executables with a structured argument list.
- Canonicalize paths and reject symlink escapes, traversal and unsafe archive entries.
- Verify publisher signatures and hashes before installation; reject tampered packages.
- Privileged package operations use a narrow PolicyKit-authorized helper. Windows installers never receive host root privileges.
- App sandbox permissions are least-privilege and revocable.
- Keep the host OS identity truthful. Compatibility identity is scoped to the selected sandbox/prefix.
- Record install and launch results, but do not claim compatibility without a repeatable application-specific test.

## Acceptance tests

1. The selector offers the correct target for EXE/MSI, DEB/RPM, AppImage/Flatpak/Snap and APK fixtures.
2. Ambiguous files require an explicit target; unsupported macOS packages show a clear unsupported result.
3. Selecting Windows creates or selects a prefix and never changes host OS identity.
4. Prefix drive mappings cannot escape their managed root through symlinks or path traversal.
5. A Windows test program reads the configured Windows version from inside its prefix while a native host probe still reports Linux.
6. Windows applications launch from the normal desktop shell with integrated windows, notifications, audio, clipboard and file dialogs where supported.
7. Idle compatibility runtimes do not remain resident; measure idle and active CPU/RAM use and compare launch/game performance against documented baselines.
8. Steam Windows-client behavior is tested separately from Steam Linux-client + Proton game behavior; no universal compatibility claim is made from a single launch.
9. Invalid signatures, tampered hashes, malformed archives and unknown installers are rejected.
10. Installation and launch require confirmation; privileged requests are separately authorized.


## RPM package validation

RPM detection validates the 96-byte package lead, the signature header, the aligned main header, bounded index/store sizes, and each indexed value range. The main header must contain a non-empty package-name string. A matching four-byte magic value or `.rpm` suffix alone is never sufficient; malformed and truncated headers fail closed. This is structural validation, not cryptographic signature verification.


## ELF executable validation

Native ELF and AppImage detection validates the ELF class, byte order, version, executable/shared-object type, header sizes, bounded program-header table, and file-backed segment ranges. PT_LOAD segments must not claim more file bytes than the file contains, and PT_INTERP must be a bounded absolute, NUL-terminated loader path. Launch planning checks the ELF machine against the host architecture and refuses incompatible binaries instead of passing them blindly to the kernel. This is structural and architecture preflight only: it does not resolve every shared-library dependency, validate signatures, or prove that an application will run correctly.
