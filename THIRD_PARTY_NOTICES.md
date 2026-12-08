# Third-party software

Familiar's own code is MIT-licensed (see `LICENSE`). Release builds bundle the
following libraries, which keep their own licenses.

In the AppImage, this file and the license texts are in
`usr/share/doc/familiar/` (run the AppImage with `--appimage-extract` to see
them).

## Qt 6

Familiar uses the Qt framework (modules Core, Gui, Widgets, Network, DBus and
Svg, and Qt's plugins for X11, input methods, image formats and desktop
portals), linked dynamically, under the GNU Lesser General Public License v3
(LGPL-3.0). Copyright (C) The Qt Company Ltd. and other contributors.

- License texts: `LGPL-3.0.txt` and `GPL-3.0.txt`
- Source code: https://download.qt.io/official_releases/qt/
- Because Qt is linked dynamically, you may replace the bundled Qt libraries
  with your own build of a compatible Qt version.
- Qt itself contains third-party code (for example HarfBuzz, FreeType, libjpeg
  and PCRE2), each under its own license: see
  https://doc.qt.io/qt-6/licenses-used-in-qt.html. This software is based in
  part on the work of the Independent JPEG Group.

## ICU

Qt uses ICU (International Components for Unicode) 73, bundled with it.
Copyright (C) Unicode, Inc. and others, under the Unicode License (see
`ICU-73.txt`). Source code: https://github.com/unicode-org/icu

## System libraries

Qt depends on these libraries, which the AppImage carries so that it runs
without installing anything. They are copied from the Debian/Ubuntu packages of
the machine that built the AppImage, and each package's copyright file (with
the full license texts it refers to) is in `third-party/`.

| Libraries | Used for | License |
|---|---|---|
| xcb extensions (cursor, icccm, image, keysyms, randr, render, render-util, shape, shm, sync, util, xfixes, xkb, glx), Xau, Xdmcp | talking to the X11 display | MIT |
| xkbcommon, xkbcommon-x11 | keyboard layouts | MIT |
| GLib (glib, gthread) | Qt's event loop on Linux | LGPL-2.1+ |
| D-Bus (libdbus), libsystemd | tray icon, desktop portals | AFL-2.1 or GPL-2+; LGPL-2.1+ |
| MIT Kerberos (gssapi_krb5, krb5, k5crypto, krb5support), keyutils | linked by Qt Network | MIT-style; LGPL-2+ |
| libgcrypt | needed by libsystemd | LGPL-2.1+ |
| PCRE2 (pcre2-8) | needed by GLib | BSD-3-Clause |
| libpng | images | libpng license |
| Brotli, bzip2, LZ4, XZ (liblzma), Zstandard | compression | MIT; bzip2 license; BSD-2-Clause; public domain / 0BSD; BSD-3-Clause |
| libbsd, libmd, libcap | needed by the libraries above | BSD-style, ISC; BSD-3-Clause |

The exact list depends on the build machine; the files in `third-party/` are
always the ones for the libraries actually bundled.

The LGPL libraries are linked dynamically: you may replace them with your own
builds of compatible versions. Their source code is available from the
distribution's package archive (for Ubuntu: https://launchpad.net/ubuntu/+source/<package>).
