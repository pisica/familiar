#pragma once

#include <qwindowdefs.h> // WId

// Keyboard focus across applications: needed to type a quick note while a game
// has focus, and to hand focus back to the game afterwards.
// Implementations: x11/WindowFocusX11.cpp; stub/WindowFocusStub.cpp elsewhere.
namespace familiar::platform {

// The window that has keyboard focus, in any application (0 if unknown).
[[nodiscard]] WId activeWindow();

// Asks the window manager to focus `window`. Unlike QWidget::activateWindow(),
// this is a user-initiated request that focus-stealing prevention lets through.
void activateWindow(WId window);

} // namespace familiar::platform
