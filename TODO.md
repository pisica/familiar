# To do

## 1. AppImage release

Package Familiar as an AppImage with Qt bundled (Linux Mint ships Qt 6.4; Familiar
needs ≥ 6.7). Installing should be as minimal an operation as possible while
covering what's required. To nail down when building it:

- where the AppImage (the app binary) goes
- where the data folder is (today: `~/.local/share/familiar`)
- whether to add a menu entry, and the icon files that needs (the icon is
  currently drawn in code)
- versioning: tag releases, keep a changelog

Decided against for now: start at login, adding `familiar` to PATH. Running
the dev build and the installed app at the same time is not a concern.

## Later: CI on GitHub

Build and test on every push and pull request; build the AppImage from release
tags. A separate step after the AppImage release.
