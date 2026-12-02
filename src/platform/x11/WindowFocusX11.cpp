#include "platform/WindowFocus.h"

#include "platform/x11/X11Support.h"

#include <cstdlib>

namespace familiar::platform {

WId activeWindow()
{
    xcb_connection_t *c = x11::connection();
    if (!c)
        return 0;
    const auto cookie = xcb_get_property(c, 0, x11::rootWindow(), x11::atom("_NET_ACTIVE_WINDOW"),
                                         XCB_ATOM_WINDOW, 0, 1);
    xcb_get_property_reply_t *reply = xcb_get_property_reply(c, cookie, nullptr);
    if (!reply)
        return 0;
    WId window = 0;
    if (xcb_get_property_value_length(reply) >= int(sizeof(xcb_window_t)))
        window = *static_cast<const xcb_window_t *>(xcb_get_property_value(reply));
    std::free(reply);
    return window;
}

void activateWindow(WId window)
{
    xcb_connection_t *c = x11::connection();
    if (!c || window == 0)
        return;

    // EWMH _NET_ACTIVE_WINDOW request. Source indication 2 ("pager") marks it
    // as a direct user action, which focus-stealing prevention lets through.
    constexpr uint32_t kSourcePager = 2;
    xcb_client_message_event_t event{};
    event.response_type = XCB_CLIENT_MESSAGE;
    event.format = 32;
    event.window = static_cast<xcb_window_t>(window);
    event.type = x11::atom("_NET_ACTIVE_WINDOW");
    event.data.data32[0] = kSourcePager;
    event.data.data32[1] = XCB_CURRENT_TIME;
    xcb_send_event(c, 0, x11::rootWindow(),
                   XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,
                   reinterpret_cast<const char *>(&event));
    xcb_flush(c);
}

} // namespace familiar::platform
