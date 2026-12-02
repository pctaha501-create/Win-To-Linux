# Stage 4 — Graphics and desktop session

The target root filesystem now includes a conservative, hardware-friendly Xorg + XFCE desktop with LightDM. The graphical stack is installed only into the isolated target rootfs; the Ubuntu build host's display manager, compositor, session, kernel and bootloader are never changed.

## Included components
- Xorg server, common input and video driver metapackages
- Mesa OpenGL/EGL and Vulkan userspace drivers
- XFCE desktop and terminal, Thunar file manager
- LightDM with GTK greeter; automatic login is disabled
- D-Bus, PolicyKit, GVfs, NetworkManager tray integration
- PipeWire/WirePlumber audio integration
- Noto/DejaVu fonts, XDG utilities and X11 utilities

## Boot/session behavior
The target defaults to `graphical.target`. LightDM presents a login screen and selects the XFCE X11 session. X11 is the initial compatibility baseline; Wayland is not claimed as supported by this stage. GPU acceleration depends on the target hardware and available kernel driver; Mesa software rendering remains a fallback.

## Validation
`os/scripts/test-desktop-session.sh` checks installed package state, Xorg/XFCE/LightDM executables, session descriptor, display-manager configuration, graphical target and Mesa DRI files. CI runs this against the isolated rootfs before constructing the BIOS/UEFI boot disk.

This stage does not yet deliver the final live ISO, installer, RPM runtime, Windows/Android app execution or a polished custom shell. Those remain later roadmap work.
