#pragma once

#include "core/Result.h"

#include <QString>
#include <QStringList>

// Recording what a tool prints (its standard output and error) somewhere the
// system keeps to a bounded size by itself. Tools can outlive Familiar, so a
// file of their output that Familiar manages could grow without limit.
// Implementations: linux/ToolOutputLinux.cpp (the systemd journal);
// stub/ToolOutputStub.cpp elsewhere (no recording).
namespace familiar::platform {

[[nodiscard]] bool canRecordToolOutput();

struct ProgramCall {
    QString program;
    QStringList arguments;
};

// How to start `call` with its output recorded under `name`. The process that
// starts becomes `call.program` itself, so it can be tracked as usual.
[[nodiscard]] ProgramCall recordingOutput(const QString &name, const ProgramCall &call);

// What was recorded under `name`: its last `maxLines` lines, oldest first,
// each with the time it was printed. Empty if nothing was recorded.
[[nodiscard]] Result<QString> recordedToolOutput(const QString &name, int maxLines);

} // namespace familiar::platform
