#pragma once

#include <QString>

// Running from an AppImage. Its runtime sets variables describing the image
// (APPIMAGE, APPDIR, OWD, ARGV0) that are meant for Familiar alone: programs
// Familiar starts would inherit them, and some act on them (an Electron app
// that updates itself may take APPIMAGE for its own file and overwrite it).
namespace familiar::platform {

// Remembers which AppImage Familiar was started from, then removes the
// runtime's variables from Familiar's environment, so that tools, links and
// anything else Familiar starts get the environment the user's desktop gave.
// Called first thing in main(), before any thread or process is started.
void leaveAppImageEnvironment();

// The AppImage file the user started; empty when not running from one.
[[nodiscard]] QString appImagePath();

} // namespace familiar::platform
