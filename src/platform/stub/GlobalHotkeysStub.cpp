// Global hotkeys for platforms without a native implementation yet: every
// registration fails with an explanation (the command line still works).
#include "platform/GlobalHotkeys.h"

namespace familiar::platform {

GlobalHotkeys::GlobalHotkeys(QObject *parent) : QObject(parent) { }

GlobalHotkeys::~GlobalHotkeys() = default;

Result<> GlobalHotkeys::registerHotkey(int, const QKeySequence &)
{
    return failure(tr("Global hotkeys aren't supported on this platform yet."));
}

void GlobalHotkeys::unregisterAll() { }

bool GlobalHotkeys::nativeEventFilter(const QByteArray &, void *, qintptr *)
{
    return false;
}

} // namespace familiar::platform
