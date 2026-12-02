// Process tracking for platforms without a native implementation yet (Windows,
// macOS): tools can still be started, but they never show as running.
#include "platform/Process.h"

namespace familiar::platform {

ProcessToken processToken(qint64)
{
    return 0;
}

void terminateProcessTree(qint64, Termination) { }

} // namespace familiar::platform
