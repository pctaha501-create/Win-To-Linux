# MMD Universal App Engine — Stage 4
The engine inspects an application file, identifies its format, selects a runtime only when required tools are present, and returns a structured launch/install/removal plan. Plans keep program and arguments separate; no shell command string is evaluated.
## Initial format coverage
- Linux ELF and AppImage
- DEB and RPM packages
- Flatpak bundles and Snap packages
- Windows PE EXE and MSI installers
- Android APK
- Shell scripts, Python scripts and Java archives
## Safety contract
- Inspection never executes the selected file.
- A plan is data only; the UI must request user confirmation before starting it.
- Commands use an executable plus an argument list; no shell interpolation.
- Input paths must resolve to existing regular files; symlink paths are rejected.
- Privileged package actions use PolicyKit; Windows applications are not elevated.
- Proton is selected only when a compatibility-data path is explicitly configured.
- Waydroid support is conditional on an installed runtime; the engine does not install or configure Android images.
## Current boundary
The core provides signature/extension inspection, runtime capability discovery, and launch/install/remove planning. The test suite verifies core signatures, backend selection, safe identifiers and argument separation. UI integration, dependency installation workflows, managed lifecycle state, Proton prefix provisioning, and a configured Waydroid image still require integration and disposable-runtime qualification. No third-party compatibility is implied by identifying a format or starting a process.
