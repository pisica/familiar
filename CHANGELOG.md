# Changelog

All notable changes to Familiar are recorded here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and Familiar uses
[Semantic Versioning](https://semver.org/spec/v2.0.0.html). Until 1.0.0, a
minor version (0.x.0) may change behavior in ways that aren't backward
compatible; the notes file format is kept readable by every later version.

## [Unreleased]

## [0.1.0] - 2026-12-10

The first release.

### Added

- Always-on-top overlay showing the current game's **current state** as a
  checklist. It never takes focus from the game, and can be moved, resized and
  made more or less transparent.
- Quick-note bar on a global hotkey: plain notes go to the current state,
  `#tag` notes go to that tag's page, with tag completion.
- Main window with games (create, rename, delete to trash), the current-state
  checklist, and one Markdown page per tag: a formatted view, a text editor,
  search across pages, rename and merge.
- Pasting from web pages keeps paragraphs, lists, tables and links as Markdown.
- Companion tools and links per game: start, stop or open them, start them
  when a game is selected, and choose whether each stops when Familiar quits.
  Running tools stay tracked across game switches, renames, deletes and
  Familiar restarts.
- Tray icon with the same menu as the overlay.
- Global hotkeys on X11 (quick note, show/hide overlay, main window),
  changeable in Settings.
- Single instance with a command line (`familiar [show|hide|toggle|quick|main|quit]
  [--context NAME] [--data DIR]`), for scripts and game launchers.
- Settings: hotkeys, overlay opacity, moving the notes folder (copied and
  verified before the originals are removed), and adding Familiar to the
  desktop's applications menu.
- Notes stored as plain Markdown files, one folder per game, apart from
  per-computer settings and state, so the notes folder can be synced.
- Log file in `~/.local/state/familiar/`, rotated at about 1 MB.
- AppImage packaging for x86_64 Linux, with Qt bundled.

[Unreleased]: https://github.com/pisica/familiar/compare/v0.1.0...HEAD
[0.1.0]: https://github.com/pisica/familiar/releases/tag/v0.1.0
