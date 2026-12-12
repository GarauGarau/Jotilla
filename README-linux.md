# Jotilla for Linux

The [Linux branch](https://github.com/GarauGarau/Jotilla/tree/linux) builds a native C17 and GTK 3 desktop app for X11 and Wayland. Thanks to [BravoRicDev](https://github.com/BravoRicDev) for the original port and tests in [PR #1](https://github.com/GarauGarau/Jotilla/pull/1).

## Install or run the preview

Get the x86-64 [1.11.1 downloads and SHA-256 checksums](https://github.com/GarauGarau/Jotilla/releases/tag/v1.11.1). Both editions were built on Ubuntu 24.04 and use system GTK 3 libraries.

For the Debian package, run the following in your download directory. You can also use Ubuntu's software installer.

```sh
sudo apt install ./Jotilla-Setup-amd64.deb
jotilla
```

For the portable edition, extract the archive to a writable folder.

```sh
tar -xzf Jotilla-portable-x86_64.tar.gz
./Jotilla/jotilla
```

Keep `portable.flag` beside the executable. Jotilla then stores notes in the adjacent `notes` folder by default. Portable mode leaves login settings alone. Close Jotilla before switching editions.

## Keyboard and desktop integration

| Action | X11 shortcut | Desktop command |
|---|---|---|
| New note | Ctrl + Shift + Space | `jotilla --new` |
| Search all notes | Ctrl + Shift + Space, Space | `jotilla --search` |

Hold Ctrl and Shift and tap Space once for a note, twice within 300 ms to search without creating a note. On X11 the shortcuts work while Jotilla is running. Ctrl + Alt + Numpad Add also creates a note. Where the desktop supports XEmbed, use the tray icon to recall the last note, double-click to browse or right-click for startup options.

On native Wayland, bind Ctrl + Shift + Space to `jotilla --shortcut` in your desktop settings. Disable key repeat for this binding if your compositor offers it. The two direct commands in the table are also available. For a portable copy, use the absolute path to the executable. Jotilla forwards these requests to the running instance through D-Bus. The compositor controls placement and always-on-top behavior. The X11 tray icon and global key grabs are unavailable on native Wayland.

Inside a note use Ctrl + E for the explorer, Ctrl + Shift + F for search, Ctrl + T for tags and Ctrl + S to save. Type a query in search and press Enter to open the first match. Press F5 in the explorer to reload external changes.

Use Shift + Enter on a first line starting with `#` for a title or after an isolated `*` for a checklist. Right-click text for palettes and the title bar for note settings, including scrollable text. Close a note with × to keep it in the archive.

## Archive and calendar

The installed edition defaults to `$XDG_DATA_HOME/jotilla/notes` (usually `~/.local/share/jotilla/notes`). The location preference lives in `$XDG_CONFIG_HOME/jotilla/archive.path` (usually `~/.config/jotilla/archive.path`). The explorer can open another archive or move the current one.

Back up the entire archive, including UTF-8 TXT files, companion RTF files and UTF-16LE `notes.ini`. Close Jotilla before syncing across devices. Preserve modification times. The editor supports Jotilla formatting and may display imported rich text differently from Windows RichEdit or AppKit.

Use the note's calendar button to assign a day. In the annual calendar, **Assigned** shows those dates. **Edited** uses the local day of the last text or title save, starting with the first save. Changing tags, formatting or assignment leaves the edited day unchanged.

## Build and test on Ubuntu 24.04

```sh
sudo apt install build-essential pkg-config libgtk-3-dev libxtst-dev cmake ninja-build dpkg-dev xvfb xauth at-spi2-core dbus-x11 x11-xserver-utils
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
dbus-run-session -- xvfb-run -a ctest --test-dir build --output-on-failure --timeout 100
cpack --config build/CPackConfig.cmake -B dist
```

The [Linux workflow](https://github.com/GarauGarau/Jotilla/actions/workflows/linux.yml) also runs the test suite under AddressSanitizer and UndefinedBehaviorSanitizer, launches Jotilla under headless Weston, installs the Debian package and tests portable storage. See the [port notes](docs/linux-port-plan.md) for the source layout and remaining hardware checks.
