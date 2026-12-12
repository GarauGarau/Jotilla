# Linux port notes

The original [design and implementation plan](https://github.com/GarauGarau/Jotilla/blob/93fd7219dda2c37380fb34aa962300f52963c419/docs/linux-port-plan.md) accompanies [BravoRicDev's port](https://github.com/GarauGarau/Jotilla/pull/1). See the [Linux guide](../README-linux.md) for current builds, shortcuts and packages.

## Implementation

- `src/linux/main.c` owns the session, note windows, desktop actions and tray. `platform.c` handles OS-specific behavior.
- `store.c` owns archive locking, migration, file access and search. It indexes metadata, loads rich text on demand and records the last TXT write independently of the assigned date. Moving the archive verifies the destination before removing managed source files.
- `note_window.c` and `rtf.c` handle GTK editing and formatting. The color picker uses the shared `src/popular_palettes.inc` table.
- `archive_window.c` and `calendar.c` display search results, date and tag filters, annual counts and day lists.
- `CMakeLists.txt` builds the C17 application and native tests. CPack produces the Debian package. The AppImage and Flatpak recipes remain experimental.

## Release checks

CI covers archive transfer and failure recovery, metadata preservation, dates, search, formatting, X11 window interactions, desktop actions, Wayland startup and packaging. For a desktop release, also exercise real multi-monitor moves, fractional scaling, drag and drop between applications, session login and the target compositor's window rules. Native Wayland shortcuts are configured by the user in the desktop environment.
