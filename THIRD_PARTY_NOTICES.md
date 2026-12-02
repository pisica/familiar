# Third-party software

Familiar's own code is MIT-licensed (see `LICENSE`). Release builds bundle the
following libraries, which keep their own licenses.

## Qt 6

Familiar uses the Qt framework (modules Core, Gui, Widgets and Network),
linked dynamically, under the GNU Lesser General Public License v3
(LGPL-3.0). Copyright (C) The Qt Company Ltd. and other contributors.

- License text: https://www.gnu.org/licenses/lgpl-3.0.html
- Source code: https://download.qt.io/official_releases/qt/
- Because Qt is linked dynamically, you may replace the bundled Qt libraries
  with your own build of a compatible Qt version.

Release packages (such as the AppImage) must include this file and the full
LGPL-3.0 and GPL-3.0 license texts next to the bundled Qt libraries.
