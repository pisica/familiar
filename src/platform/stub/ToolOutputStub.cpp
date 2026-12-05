// Platforms without a place to record tool output yet: tools' output is not kept.
#include "platform/ToolOutput.h"

#include <QCoreApplication>

namespace familiar::platform {

bool canRecordToolOutput()
{
    return false;
}

ProgramCall recordingOutput(const QString &, const ProgramCall &call)
{
    return call;
}

Result<QString> recordedToolOutput(const QString &, int)
{
    return failure(QCoreApplication::translate(
        "ToolOutput", "Recording tool output isn't supported on this system."));
}

} // namespace familiar::platform
