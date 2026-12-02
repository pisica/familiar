#pragma once

#include <QtGlobal>

// Tracking and stopping processes started detached (companion tools).
// Implementations: linux/ProcessLinux.cpp; stub/ProcessStub.cpp elsewhere.
namespace familiar::platform {

// Identifies one specific process instance, so a recycled pid is never mistaken
// for a tool we started. 0 means "not running".
using ProcessToken = quint64;

[[nodiscard]] ProcessToken processToken(qint64 pid);

// True only if `pid` is still the exact process `token` was taken from. An
// unknown token (0) never matches, so we never signal a process we can't identify.
[[nodiscard]] inline bool isSameProcessRunning(qint64 pid, ProcessToken token)
{
    return token != 0 && processToken(pid) == token;
}

enum class Termination {
    Graceful, // ask to exit (SIGTERM)
    Forced    // kill (SIGKILL)
};

// Stops the process and the children it started (e.g. a launcher script's app).
void terminateProcessTree(qint64 pid, Termination termination);

} // namespace familiar::platform
