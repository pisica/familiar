# Familiar

**A companion for your games: where you left off, what you're working toward,
and the tools you play with.**

<!-- Screenshot or short video of the overlay over a game, and the main window. -->

Come back to a game after months, or years, and pick up where you left off.
Familiar keeps notes for each game:
- a small always-on-top overlay shows your **current state**: what you're
  doing, what you're saving materials for, short-term goals
- tag pages hold what you want to keep: builds, party roles, how a mechanic
  works
- a quick-note hotkey adds notes without leaving the game
- the companion apps you use with each game (build planners, trade tools,
  wikis) start from one place

Your notes are plain Markdown files in a folder you choose. You can read,
edit, back them up or sync them with any other tool.

**Platform:** Linux (x86_64) on X11. On Wayland, Familiar runs through
XWayland, but its global hotkeys and overlay need an X11 session to work
fully. Wayland and Windows support is planned.

**Games must run in borderless windowed mode** for the overlay to show on top.
Nothing can draw over a game in exclusive fullscreen. Most games offer a
borderless or windowed-fullscreen option.

## Install

Download `Familiar-<version>-x86_64.AppImage` from the
[latest release](https://github.com/pisica/familiar/releases/latest), then make
it executable and start it:

```
chmod +x Familiar-*-x86_64.AppImage
./Familiar-*-x86_64.AppImage
```

It runs on Ubuntu 22.04, Debian 12, Linux Mint 21 or newer, and other
distributions from 2022 on (glibc 2.35 or newer). Nothing else needs
installing: Qt and the libraries it uses are inside the AppImage. To start Familiar from your desktop's applications menu, open
**Settings** in the main window and choose **Add to menu**.

**Updating:** replace the AppImage with the new one. If the new file has a
different name or folder, start it once from there and the menu entry follows
it.

**Uninstalling:** in Settings, choose **Remove from menu**, then delete the
AppImage. Your notes stay in the notes folder (see [Notes](#notes)); delete
them too if you no longer want them.

If the AppImage doesn't start, run it from a terminal to see why:
- `libOpenGL.so.0: cannot open shared object file`: install your
  distribution's `libopengl0` package (`sudo apt install libopengl0` on Debian,
  Ubuntu or Mint). Most desktops already have it.
- on systems without FUSE, `./Familiar-*-x86_64.AppImage --appimage-extract-and-run`
  runs it without mounting the image.

To build Familiar yourself instead, see [Building](#building).

## Notes

Press the quick-note hotkey, type, and press Enter:

| You type | It goes to |
|---|---|
| `Saving dragon bone for Dorian's staff` | the current state (a checklist) |
| `#dorian Knight Enchanter, Spirit Blade first` | the `dorian` page (created if new) |
| `#dorian #builds Spirit Blade first` | both pages |

Tags ignore case. Multi-word tags use hyphens (`#war-table`). Typing `#`
suggests existing tags. Escape cancels the note.

Click an item in the overlay to tick it off. The overlay never takes focus,
so the game keeps it. Drag the overlay to move it, and drag its right or bottom
edge, or the grip in its bottom-right corner, to resize it. Long items wrap,
and the list scrolls when it doesn't fit.

## Main window

Open it with ☰ on the overlay, Ctrl+Alt+M, or `familiar main`.

- **Game**: pick, create, rename or delete a game context. Names are unique
  ignoring case ("Diablo IV" and "diablo iv" are the same game). Deleted
  contexts and pages go to the trash.
- **Tools**: companion apps (Path of Building, trade tools, ...) and links
  (wikis, build sites) for this game. Start, Stop or Open each one, or use
  **Start all**. Right-click a tool to edit it, see its output or remove it.
  Options per tool:
  - **Start when this game is selected** (links open instead)
  - **Stop when Familiar quits**: off by default, so a tool like Path of
    Building stays open after you quit Familiar

  Tools run on their own, so they keep running if Familiar restarts.
  Familiar never starts or stops the game itself.

  **Also running** lists running tools that aren't in the current game's list,
  each with a Stop button:
  - tools from other games (after you switch)
  - tools from deleted games
  - tools removed while running

  Renaming a game keeps its running tools tracked.
- **Current state** is pinned at the top of the pages, and shows as a
  checklist: tick or untick an item with its checkbox, click its text to fix
  or reword it (Enter saves, Escape cancels), and hover it for ✕ to delete it.
  The field at the bottom adds an item. Ticked items stay, crossed out, until
  **Clear done items** removes them; the overlay only shows the open ones.
  Lines in `_now.md` that aren't checklist items (from editing the file by
  hand) are kept as they are but not shown, and a note says how many there are.
- **Pages**: one page per tag. Pages open formatted, with tables, headings, lists and clickable links.
  **Edit** switches to the Markdown text and **View** switches back. Changes
  save automatically. The formatted view keeps text laid out as typed: every
  line break, blank line and indent shows, and only `#` headings, `- ` / `1. `
  lists and `|` tables change how text looks.
  Pasting from a web page keeps its paragraphs, line breaks, lists, tables
  (as `| a | b |` rows) and links; images and styling are dropped. Ctrl+Shift+V
  pastes plain text unchanged. Some sites (AI chat answers, for one) copy
  everything as a single line: use their own Copy button instead.
  Right-click a page to rename it, merge it into another page or delete it.
  The search box above the list shows only the pages whose name or text
  contains what you type, with the number of matches and a snippet. Opening a
  result highlights every match and scrolls to the first (in the current
  state, the matching items). Escape or ✕ clears it.

Notes are plain Markdown, one folder per game context, in the notes folder
(`~/.local/share/familiar` unless you moved it in Settings):

```
~/.local/share/familiar/
  contexts/Dragon Age Inquisition/
    _now.md                          current state (- [ ] / - [x] items)
    dorian.md                        one page per tag
    tools.json                       this game's tools
  .trash/                            deleted pages, if the system trash isn't available
```

What belongs to this computer rather than to your notes is kept apart, so a
notes folder you sync between computers carries only notes:

```
~/.config/familiar/settings.ini      hotkeys, overlay position/size/opacity,
                                     last game, where the notes folder is
~/.local/state/familiar/
  running.json                       tools started by Familiar that are running
  familiar.log                       Familiar's own log
```

The log rotates to `familiar.log.1` at about 1 MB, so it takes about 2 MB at
most. Earlier versions kept `settings.ini` and `running.json` in the notes
folder; Familiar moves them to their new places on its first start.

With `--data`, `FAMILIAR_DATA` or a dev build, everything is kept inside that
one folder instead: notes, `settings.ini`, `running.json` and the log (in
`logs/`). Such a run never touches the standard folders.

What tools print is not kept: tools can outlive Familiar, and a file of their
output could grow without limit. To find out why a tool misbehaves, turn on
**Record what tools print** in Settings (off each time Familiar starts), start
the tool again, then right-click it and choose **Show output**. The output goes
to the system journal, which keeps it to a bounded size on its own
(`journalctl --user -t familiar-tool-<id>` shows it too).

## Tray icon and settings

The tray icon opens the main window on click. Its menu, the same as the
overlay's ⚙ menu, has:
- show/hide the overlay
- switch game
- **Running tools**: stop any tool, from any game
- Quit

Quick note has its own hotkey and overlay button; Settings and the game's
folder are in the main window.

**Quitting.** If tools set to *Stop when Familiar quits* are running, Quit
lists them and lets you tick the ones to keep running this time (or keep all
of them). Tools get a few seconds to close cleanly and are then force-closed.
`familiar quit` from a script, or logging out, applies each tool's setting
without asking.

**Settings** (⚙ Settings in the main window):
- **Hotkeys:** click a field and press the keys; clear a field to turn that
  hotkey off. Changes apply immediately. If another app already uses a key
  combination, you're told and nothing changes.
- **Overlay background opacity**, with a live preview.
- **Record what tools print**: see Tools above.
- **Notes folder:** where your notes are, and **Move…** to put them
  elsewhere, for example in a folder you sync between computers. If you pick a
  folder with other files in it, the notes go in a `Familiar` folder inside
  it. Familiar copies the notes, checks every file of the copy, removes the
  originals (only those whose copy is identical), and restarts; tools keep
  running. If the copy fails, nothing changes. Picking a folder that already
  has Familiar notes switches to those instead, leaving the current ones where
  they are. Not available with `--data`, `FAMILIAR_DATA` or a dev build.
- **Applications menu** (Linux): add Familiar to your desktop's applications
  menu, or remove it again. The entry starts the copy of Familiar you added it
  from (the AppImage, when running from one). If you move or rename that
  AppImage, the entry follows it the next time you start it from its new
  place. If the menu starts a different copy, Settings says which and offers
  to switch. The entry is `~/.local/share/applications/familiar.desktop`, with
  its icon in `~/.local/share/icons/hicolor/<size>/apps/familiar.png`, one
  per size.

## Hotkeys (Linux, X11)

| Default | Action |
|---|---|
| Ctrl+Alt+N | quick note |
| Ctrl+Alt+O | show/hide the overlay |
| Ctrl+Alt+M | main window |

Change them in Settings.

## Command line

```
familiar [show|hide|toggle|quick|main|quit] [--context NAME] [--data DIR]
```

Each command goes to the running instance, starting it if needed. For example,
`familiar --context "Path of Exile 2"` switches the overlay to that game
(matched ignoring case, and created if needed). This is handy in a Lutris
pre-launch script, or bound to a desktop shortcut.

Data folder: `--data`, else `$FAMILIAR_DATA`, else `devdata/` in the repo for
dev builds, else the standard folders (see Notes above).

## Troubleshooting

Familiar logs to `~/.local/state/familiar/familiar.log`, and to the terminal
when there is one: startup details, game switches, tools started and stopped,
every error shown on screen, Qt's own warnings, and "Quit normally" at the
end. A log that ends without that line means Familiar crashed. Note text is
never logged. Attach the log when [reporting a bug](https://github.com/pisica/familiar/issues/new/choose).

Logging categories: `familiar.app`, `familiar.ipc`, `familiar.tools`,
`familiar.hotkeys`, `familiar.ui` (errors shown to the user). Info and above
are logged by default. For more, for one run:

```
QT_LOGGING_RULES="familiar.*.debug=true" familiar
```

or, to keep it on, put `familiar.*.debug=true` under `[Rules]` in
`~/.config/QtProject/qtlogging.ini` (delete the file to go back).

## Building

Requirements:
- CMake ≥ 3.21, Ninja and pkg-config
- a C++23 compiler: GCC ≥ 13, Clang ≥ 17 or MSVC 2022
- Qt ≥ 6.7 (Core, Gui, Widgets, Network)
- on Linux, the X11 development headers

On Debian, Ubuntu or Linux Mint:

```
sudo apt install cmake ninja-build pkg-config g++ libgl1-mesa-dev libxkbcommon-dev \
    libx11-dev libxcb1-dev libxcb-cursor0
```

Distributions often ship an older Qt. A current one can be installed into your
home folder with [aqtinstall](https://github.com/miurahr/aqtinstall), no root
needed:

```
pipx install aqtinstall
aqt install-qt linux desktop 6.11.3 linux_gcc_64 -O ~/.local/opt/Qt
```

The `dev` preset looks for Qt there. If your Qt is elsewhere, pass
`-DCMAKE_PREFIX_PATH=/path/to/Qt/<version>/gcc_64` when configuring, or put it
in a `CMakeUserPresets.json` (ignored by git).

```
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
./build/dev/bin/familiar
```

The `release` preset builds an optimized version in `build/release/`.

To build an AppImage (Linux, x86_64), with Qt and the other libraries bundled:

```
packaging/linux/build-appimage.sh
```

It makes a release build, runs the tests, installs into `build/AppDir` and
packs `build/Familiar-<version>-x86_64.AppImage` with
[linuxdeploy](https://github.com/linuxdeploy/linuxdeploy) and its Qt plugin
(downloaded once, at pinned versions, into `build/appimage-tools/`). The
AppImage runs on distributions with the same or a newer glibc than the
machine it was built on. Releases are built on Ubuntu 22.04 with GCC 12 by
`.github/workflows/release.yml`, when a `v*` tag is pushed.

Options:

| Option | Default | Meaning |
|---|---|---|
| `FAMILIAR_BUILD_TESTS` | `ON` | build the unit tests |
| `FAMILIAR_WARNINGS_AS_ERRORS` | `OFF` | `-Werror` / `/WX` (use in CI) |
| `FAMILIAR_DEV_DATA_DIR` | empty | default data folder baked into dev builds (the `dev` preset uses `devdata/`) |

Code style: `.clang-format` (run `clang-format -i` on changed files) and
`.editorconfig`. The build uses strict warnings and Qt's strict string
handling: no implicit `char*` ↔ `QString` conversions; use `u"..."_s`.

To check the UI without a screen (or without covering a running game):

```
FAMILIAR_DEBUG_GRAB=/some/dir QT_QPA_PLATFORM=offscreen ./build/dev/bin/familiar main
```

This saves `main.png` and `overlay.png` in that folder. Add
`FAMILIAR_DEBUG_GRAB_DIALOGS=1` to also save `settings.png` and, if tools set
to stop on quit are running, `quit.png`.

## Project layout

```
src/
  core/       notes, tools and their storage. Qt Core only, no GUI, fully unit tested.
  platform/   OS integration: process tracking, window focus, global hotkeys.
              One header per feature; x11/, linux/ and stub/ implementations.
  app/        application services: typed settings, command-line requests and
              the single-instance channel, tool processes, folder watching.
  ui/         widgets and dialogs: overlay, quick-note bar, main window panels.
  Application.*  owns everything above and wires it together.
  main.cpp       command line, single-instance hand-off, startup.
tests/        one Qt Test suite per component (tst_*.cpp).
packaging/    install rules and the AppImage build (packaging/linux/).
art/          icon sources and the script that renders the icon sizes.
```

Each layer only depends on the ones above it in this list. Fallible operations
return `familiar::Result<T>` (`std::expected<T, QString>`): a value, or an
error message ready to show the user.

## Roadmap

- Wayland: global hotkeys and the overlay without XWayland
- Windows, then macOS. Tools already start there, but their running state
  isn't tracked yet.

Changes in each release are listed in [CHANGELOG.md](CHANGELOG.md).

## Feedback

Bug reports and ideas are welcome as
[issues](https://github.com/pisica/familiar/issues/new/choose).

## License

Familiar is released under the MIT License: see `LICENSE`. Release builds
bundle Qt under the LGPL-3.0: see `THIRD_PARTY_NOTICES.md`.
