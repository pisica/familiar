// Window focus for platforms without a native implementation yet: the quick-note
// bar relies on Qt's own activation and focus isn't handed back to the game.
#include "platform/WindowFocus.h"

namespace familiar::platform {

WId activeWindow()
{
    return 0;
}

void activateWindow(WId) { }

} // namespace familiar::platform
