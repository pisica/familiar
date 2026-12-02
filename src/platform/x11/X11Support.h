#pragma once

#include <xcb/xcb.h>

struct _XDisplay;

// Access to the X11 connection Qt uses. Only valid when the app runs on the
// "xcb" platform plugin (not Wayland, not offscreen): all helpers return
// null/none otherwise, and callers must treat that as "not supported".
namespace familiar::platform::x11 {

[[nodiscard]] xcb_connection_t *connection();
[[nodiscard]] _XDisplay *display();
[[nodiscard]] xcb_window_t rootWindow();

// Interned once per name and cached.
[[nodiscard]] xcb_atom_t atom(const char *name);

} // namespace familiar::platform::x11
