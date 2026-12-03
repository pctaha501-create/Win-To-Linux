# Visual design and customization

## Product naming
Visible application names stay short and generic. Use names such as **Files**, **Settings**, **Themes**, **Terminal**, **Store**, **Monitor**, and **Photos**. Do not prefix every application with the distribution name. Reserve **NoEmolaturOS** for system identity, installer, release metadata, and About information.

## Default desktop
The out-of-box desktop should feel complete and familiar without requiring setup:
- polished light and dark appearances, with a restrained neutral surface palette;
- one consistent icon family, typography scale, spacing system, and window treatment;
- a clear taskbar, launcher, notifications, quick settings, and coherent application chrome;
- sensible motion and translucency, reduced automatically on low-power graphics;
- readable contrast and accessible focus states.

## Customization goal
Customization is a first-class system capability, not a handful of wallpaper toggles. Users should be able to reshape the desktop while retaining a usable default:
- colors, accent, light/dark mode, typography, icon packs, cursors, wallpaper and slideshow;
- taskbar/dock position, size, alignment, grouping, transparency, and auto-hide;
- launcher layout, widgets, desktop panels, window borders, corner radius, shadows, and animation;
- save, duplicate, export, import, and restore complete profiles;
- provide presets inspired by familiar desktop patterns, without locking the user into one layout.

## Architecture direction
Keep the shell modular: layout, panel, launcher, window decoration, widgets, and theme tokens should be independently replaceable. Themes are declarative data, versioned and validated before activation. Imported themes must not execute arbitrary scripts; extensions require explicit permissions and isolation. Always provide a safe default profile and recovery path.

## First implementation slice
The current Qt shell exposes persistent light/dark mode. The accent selector adds six curated colors persisted through QSettings. This is a foundation, not a claim that arbitrary layouts, plugins, or every visual control are already implemented.
