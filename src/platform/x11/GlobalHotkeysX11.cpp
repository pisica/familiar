#include "platform/GlobalHotkeys.h"

#include "platform/x11/X11Support.h"

#include <QCoreApplication>

#include <cstdlib>

// Xlib last: it defines macros (None, Bool, KeyPress, ...) that clash with Qt.
#include <X11/Xlib.h>

using namespace Qt::StringLiterals;

namespace familiar::platform {
namespace {

// A grab must be registered for every combination of the lock modifiers,
// otherwise the hotkey stops working while CapsLock or NumLock is on.
constexpr uint16_t kLockVariants[] = {0, XCB_MOD_MASK_LOCK, XCB_MOD_MASK_2,
                                      XCB_MOD_MASK_LOCK | XCB_MOD_MASK_2};
constexpr uint32_t kRelevantModifiers = XCB_MOD_MASK_SHIFT | XCB_MOD_MASK_CONTROL | XCB_MOD_MASK_1
    | XCB_MOD_MASK_4;
constexpr KeySym kNoSymbol = 0;

uint16_t toX11Modifiers(Qt::KeyboardModifiers modifiers)
{
    uint16_t mask = 0;
    if (modifiers & Qt::ShiftModifier)
        mask |= XCB_MOD_MASK_SHIFT;
    if (modifiers & Qt::ControlModifier)
        mask |= XCB_MOD_MASK_CONTROL;
    if (modifiers & Qt::AltModifier)
        mask |= XCB_MOD_MASK_1;
    if (modifiers & Qt::MetaModifier)
        mask |= XCB_MOD_MASK_4;
    return mask;
}

// Qt key ("N", "F9", "Space") -> X keysym -> keycode on the current keyboard layout.
KeyCode toKeycode(Qt::Key key)
{
    const QByteArray name = QKeySequence(key).toString(QKeySequence::PortableText).toLatin1();
    KeySym sym = XStringToKeysym(name.constData());
    if (sym == kNoSymbol)
        sym = XStringToKeysym(name.toLower().constData());
    return sym == kNoSymbol ? 0 : XKeysymToKeycode(x11::display(), sym);
}

void ungrab(xcb_connection_t *c, xcb_keycode_t keycode, uint16_t modifiers)
{
    for (const uint16_t lock : kLockVariants)
        xcb_ungrab_key(c, keycode, x11::rootWindow(), modifiers | lock);
}

} // namespace

GlobalHotkeys::GlobalHotkeys(QObject *parent) : QObject(parent)
{
    QCoreApplication::instance()->installNativeEventFilter(this);
}

GlobalHotkeys::~GlobalHotkeys()
{
    unregisterAll();
    if (auto *app = QCoreApplication::instance())
        app->removeNativeEventFilter(this);
}

Result<> GlobalHotkeys::registerHotkey(int id, const QKeySequence &sequence)
{
    xcb_connection_t *c = x11::connection();
    if (!c)
        return failure(tr("Global hotkeys aren't supported in this session yet (X11 only)."));
    if (sequence.isEmpty())
        return failure(tr("No key combination given."));

    const QKeyCombination combination = sequence[0];
    const KeyCode keycode = toKeycode(combination.key());
    if (keycode == 0)
        return failure(
            tr("The key %1 isn't on this keyboard.")
                .arg(QKeySequence(combination.key()).toString(QKeySequence::NativeText)));
    const uint16_t modifiers = toX11Modifiers(combination.keyboardModifiers());

    bool grabbed = true;
    for (const uint16_t lock : kLockVariants) {
        const auto cookie = xcb_grab_key_checked(c, 1, x11::rootWindow(), modifiers | lock, keycode,
                                                 XCB_GRAB_MODE_ASYNC, XCB_GRAB_MODE_ASYNC);
        if (xcb_generic_error_t *error = xcb_request_check(c, cookie)) {
            grabbed = false;
            std::free(error);
        }
    }
    if (!grabbed) {
        ungrab(c, keycode, modifiers);
        xcb_flush(c);
        return failure(tr("%1 is already used by another application.")
                           .arg(sequence.toString(QKeySequence::NativeText)));
    }
    m_bindings.append({.id = id, .keycode = keycode, .modifiers = modifiers});
    return {};
}

void GlobalHotkeys::unregisterAll()
{
    if (xcb_connection_t *c = x11::connection()) {
        for (const Binding &binding : std::as_const(m_bindings))
            ungrab(c, static_cast<xcb_keycode_t>(binding.keycode),
                   static_cast<uint16_t>(binding.modifiers));
        xcb_flush(c);
    }
    m_bindings.clear();
}

bool GlobalHotkeys::nativeEventFilter(const QByteArray &eventType, void *message, qintptr *)
{
    if (eventType != "xcb_generic_event_t")
        return false;
    const auto *event = static_cast<const xcb_generic_event_t *>(message);
    if ((event->response_type & ~0x80) != XCB_KEY_PRESS)
        return false;

    const auto *press = static_cast<const xcb_key_press_event_t *>(message);
    const uint32_t modifiers = press->state & kRelevantModifiers;
    for (const Binding &binding : std::as_const(m_bindings)) {
        if (binding.keycode == press->detail && binding.modifiers == modifiers) {
            emit activated(binding.id);
            return true;
        }
    }
    return false;
}

} // namespace familiar::platform
