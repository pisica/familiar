#include "platform/x11/X11Support.h"

#include <QGuiApplication>
#include <QHash>

#include <cstdlib>
#include <cstring>

namespace familiar::platform::x11 {
namespace {

// Qt may hand out the X11 interface on other platforms with a null
// display/connection, so check the platform and both handles.
QNativeInterface::QX11Application *nativeX11()
{
    if (!qGuiApp || QGuiApplication::platformName() != QLatin1StringView("xcb"))
        return nullptr;
    auto *x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    return (x11 && x11->display() && x11->connection()) ? x11 : nullptr;
}

} // namespace

xcb_connection_t *connection()
{
    auto *x11 = nativeX11();
    return x11 ? x11->connection() : nullptr;
}

_XDisplay *display()
{
    auto *x11 = nativeX11();
    return x11 ? x11->display() : nullptr;
}

xcb_window_t rootWindow()
{
    xcb_connection_t *c = connection();
    if (!c)
        return XCB_WINDOW_NONE;
    return xcb_setup_roots_iterator(xcb_get_setup(c)).data->root;
}

xcb_atom_t atom(const char *name)
{
    static QHash<QByteArray, xcb_atom_t> cache;
    const QByteArray key(name);
    if (const auto it = cache.constFind(key); it != cache.constEnd())
        return *it;

    xcb_connection_t *c = connection();
    if (!c)
        return XCB_ATOM_NONE;
    const auto cookie = xcb_intern_atom(c, 0, static_cast<uint16_t>(std::strlen(name)), name);
    xcb_intern_atom_reply_t *reply = xcb_intern_atom_reply(c, cookie, nullptr);
    if (!reply)
        return XCB_ATOM_NONE;
    const xcb_atom_t result = reply->atom;
    std::free(reply);
    cache.insert(key, result);
    return result;
}

} // namespace familiar::platform::x11
