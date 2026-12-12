# <img src="assets/jotilla.png" width="36" height="36" alt="Greek iota on a yellow note"> Jotilla - Sticky notes, on silicon

Small, native notes with autosave, an archive and a calendar. Your notes stay in local files.

**[Visit the Jotilla website](https://garaugarau.github.io/Jotilla/)**

## Download

| System | Installer | Portable · no installation |
|---|---|---|
| Windows 10/11 · x64 | [Setup (.exe)](https://github.com/GarauGarau/Jotilla/releases/download/v1.11.1/Jotilla-Setup-x64.exe) | [Portable ZIP](https://github.com/GarauGarau/Jotilla/releases/download/v1.11.1/Jotilla-portable-x64.zip) |
| macOS 13+ · Apple Silicon / Intel · preview | [Setup (.pkg)](https://github.com/GarauGarau/Jotilla/releases/download/v1.11.1/Jotilla-Setup-universal.pkg) | [Portable ZIP](https://github.com/GarauGarau/Jotilla/releases/download/v1.11.1/Jotilla-portable-universal.zip) |
| Linux · Ubuntu 24.04 x86-64 · preview | [Setup (.deb)](https://github.com/GarauGarau/Jotilla/releases/download/v1.11.1/Jotilla-Setup-amd64.deb) | [Portable tar.gz](https://github.com/GarauGarau/Jotilla/releases/download/v1.11.1/Jotilla-portable-x86_64.tar.gz) |

Run the installer or extract the portable edition and launch Jotilla. For the Mac portable app, select the included `Notes.jotillaarchive` folder when prompted.

[Release notes and checksums](https://github.com/GarauGarau/Jotilla/releases). The macOS preview is not notarized. The Linux build uses GTK 3.

![Formatting, checklists and a collapsed note](docs/screenshots/notes.png)

| Action | Windows and Linux | macOS |
|---|---|---|
| New note (global) | **Ctrl + Shift + Space** | **Control + Shift + Space** |
| Search all notes (global) | **Ctrl + Shift + Space, Space** | **Control + Shift + Space, Space** |
| Open note explorer | **Ctrl + E** | **Cmd + E** |
| Search notes and tags | **Ctrl + Shift + F** | **Cmd + F** |
| Turn `#Title` into a title | **Shift + Enter** | **Shift + Enter** |
| Start a checklist after `*` | **Shift + Enter** then **Enter** continues it | **Shift + Enter** then **Enter** continues it |
| Bold, italic, underline | **Ctrl + B / I / U** | **Cmd + B / I / U** |
| Strikethrough | **Ctrl + Shift + X** | **Cmd + Shift + X** |
| Undo / redo | **Ctrl + Z / Y** | **Cmd + Z / Cmd + Shift + Z** |
| Resize note, or selected text | **Ctrl + + / −**, **Ctrl + wheel** or pinch | **Cmd + + / −**, **Cmd + wheel** or pinch |
| Edit tags | **Ctrl + T** | **Cmd + T** |

Hold **Ctrl + Shift** and tap **Space** once to create a note or twice within 300 ms to search without creating a note. Type a query and press **Enter** to open the first result. On Windows and Linux X11, **Ctrl + Alt + Numpad Add** also creates a note. The regular plus key stays free for AltGr. On native Wayland, bind Ctrl + Shift + Space to `jotilla --shortcut` in desktop settings. See the [Linux guide](https://github.com/GarauGarau/Jotilla/blob/linux/README-linux.md) for tray and window management support.

Drag the bar to move the note. Double-click its title to rename it. **− / □** folds or expands the note. **×** closes it and keeps it in the archive.

Jotilla restores open notes when you start it. If all saved notes are closed, a manual launch recalls your last note or opens the explorer. Starting at login keeps closed notes in the archive. On Wayland, the compositor controls window placement.

Right-click a note's bar and choose **Scrollable text** to allow longer
text with vertical scrolling and no visible scroll bar. Use the mouse wheel,
Page Up/Down or Ctrl+Home/End. Apply it to this note, or also make it the default
for new notes. Both choices survive restart. Other existing notes keep their mode.

Use the note's **calendar icon** to assign or remove a date. In the explorer, open the year view and choose which days to see.

- **Assigned** shows each note on the day you chose.
- **Edited** shows the local day when you first saved the note, then the day you last saved a change to the title or text. Tags, formatting, window position and assigned dates leave this day unchanged. This view uses the TXT modification time, so preserve timestamps when copying an archive.

Click a marked day to open the note or choose from a list. Search also filters calendar results.

Right-click the text for [80 color palettes](docs/palettes.md). Select text first to color just that selection. **← / →** browse, click applies, **★** applies a favorite to this note and new notes, including after restart. Right-click the bar for more options.

Search by text or tags with queries like `#work`, `"release plan"` or `-#` for untagged notes. **F5** reloads external edits. Where a tray or menu bar icon is available, single-click it to recall the last used note, double-click to open the explorer or right-click for more actions.

These recordings show an earlier Windows version. Use the shortcuts in the table above.

| Notes and shortcuts | Archive and calendar |
|---|---|
| ![Note editing walkthrough](docs/screenshots/notes-demo.gif) | ![Archive and calendar walkthrough](docs/screenshots/browser-demo.gif) |

Notes save as UTF-8 text in the archive folder. Empty notes stay unsaved. **Archive** moves or switches folders. Back up the whole folder, including `notes.ini` and RTF files. Updates and uninstall preserve your notes.

## Why Jotilla?

The name brings together three ideas:

- **Jota** recalls [iota](https://www.treccani.it/vocabolario/iota1/), the Greek letter ι in the logo and a word for a tiny amount: small thoughts, kept in a small app.
- **Jotting** is English for a brief note. To [jot something down](https://dictionary.cambridge.org/dictionary/english/jot) is to write it quickly before you forget it.
- **Postilla** is Italian for a [short annotation or added comment](https://www.treccani.it/vocabolario/postilla/), often written in a text's margin. It supplies the double **l** and the idea of a note alongside what you are doing.

## Source and builds

| Platform | Branch | Build, installation and data |
|---|---|---|
| Windows | [`windows`](https://github.com/GarauGarau/Jotilla/tree/windows) · default | [Windows guide](docs/windows.md) |
| macOS | [`macos`](https://github.com/GarauGarau/Jotilla/tree/macos) | [macOS guide](https://github.com/GarauGarau/Jotilla/blob/macos/docs/macos.md) · [Feature coverage and validation](https://github.com/GarauGarau/Jotilla/blob/macos/docs/macos-validation.md) |
| Linux | [`linux`](https://github.com/GarauGarau/Jotilla/tree/linux) | [Linux guide](https://github.com/GarauGarau/Jotilla/blob/linux/README-linux.md) |

Thanks to [BravoRicDev](https://github.com/BravoRicDev) for the original Linux port and its test suite in [PR #1](https://github.com/GarauGarau/Jotilla/pull/1).

The website lives on its own [`gh-pages` branch](https://github.com/GarauGarau/Jotilla/tree/gh-pages), with [source and publishing instructions](https://github.com/GarauGarau/Jotilla/blob/gh-pages/README.md).

[Performance measurements](docs/performance.md).

`tools/capture.ps1` regenerates the real-app screenshots and GIFs using ImageMagick and local artwork (`-BackgroundRoot`). Backgrounds: Birmingham Museums Trust — *Sundown, Loch Rannoch*, *February Fill Dyke* and *Walton-on-the-Naze*.
