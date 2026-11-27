# Dock

![Dock on RenkuOS](screenshot.png)

A macOS-style dock for RenkuOS: a floating shelf of application icons at the
bottom of the screen.

- **Magnification**: icons swell as the pointer passes over them, with a
  label above the one under the pointer.
- **Pinned and running apps**: pinned apps come first; apps you run that aren't
  pinned appear after a separator while they're running. A dot marks running
  apps. Trash sits at the end.
- **Click** opens an app (it bounces until it's up) or brings its windows to the
  front. Clicking Tracker with no windows open opens your home folder.
- **Right-click** an app for its window list, *Keep in Dock*, *Show in
  Tracker*, *Hide* and *Quit*. Right-click Trash to open or empty it.
  Right-click a separator for magnification, icon size, auto-hide and quit.
- **Drag** apps along the dock to reorder them, or up and away to remove them.
  Drop an app from Tracker onto the dock to pin it, drop files on an app to open
  them with it, or drop them on Trash.
- **Frosted shelf**: RenkuOS windows can't be translucent, so the dock captures
  the desktop behind itself and draws a blurred, tinted copy.

Settings live in `~/config/settings/Dock settings`.

## Building

Cross-compiling from a host with a RenkuOS build tree (x86_64):

    RENKU_SOURCE=/path/to/Source ./build.sh

The binary is `objects/Dock`. On RenkuOS itself, run `make`. To build it in
the tree, copy this folder to `src/apps/dock` and add it to
`src/apps/Jamfile`.

To start it at login, add this line to
`~/config/settings/boot/UserBootscript`:

    /path/to/Dock &

## Known limits

- The dock is always at the bottom of the screen.
- The frosted background is captured when the dock grows or when you switch
  workspace, so a window moved behind the shelf shows through slightly stale
  until then.
- Maximized windows go underneath the dock. RenkuOS has no API for reserving
  screen space, so turn on auto-hide if that gets in the way.
