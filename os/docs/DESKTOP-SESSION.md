# NoEmolaturOS desktop platform

The Noble target uses Xorg, XFCE4, xfwm4, LightDM and Mesa as the initial supported graphical stack. LightDM starts the XFCE session; the target's XDG autostart entry then launches the existing NoEmolaturOS Qt Quick shell fullscreen. The shell supplies its own taskbar and workspace UI, so its session wrapper hides the XFCE panel while it runs and restores that panel if the shell exits. XFCE's window manager remains responsible for ordinary application windows.

The shell is built and tested on the Ubuntu Noble GitHub Actions runner, then installed into the isolated target rootfs. Its Qt runtime and QML modules are explicit target packages; no host /usr, /lib, /etc or /var trees are copied into the target.

## Session flow

1. LightDM authenticates the user.
2. XFCE starts its window manager, session services and desktop.
3. The scoped XFCE autostart entry runs /usr/bin/noemolaturos-desktop-session.
4. The wrapper hides the XFCE panel and launches /usr/bin/win-to-linux --fullscreen.
5. If the shell exits, the wrapper attempts to restore the XFCE panel; XFCE remains available for recovery.

This is an Xorg/XFCE desktop session, not a custom Wayland compositor. The shell is the primary workspace UI, while xfwm4 handles application windows. A separate compositor/window-manager project and full input/focus/clipboard/suspend hardware qualification remain future work.

## Verification

The build pipeline compiles the Qt/C++ application, runs its CTest suite including the offscreen QML smoke test, installs it into the target rootfs, verifies the session/autostart wiring, and boots the target in QEMU using BIOS and UEFI. QEMU boot proves the graphical stack reaches userspace; it does not replace visual testing on physical hardware.
