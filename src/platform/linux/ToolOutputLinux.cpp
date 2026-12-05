// Tool output goes to the systemd journal: `systemd-cat` connects the tool's
// output to it and then becomes the tool; `journalctl --user` reads it back.
// The journal keeps its own size limits, whether Familiar runs or not.
#include "platform/ToolOutput.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace familiar::platform {
namespace {

constexpr int kReadTimeoutMs = 5000;

QString tr(const char *text)
{
    return QCoreApplication::translate("ToolOutput", text);
}

} // namespace

bool canRecordToolOutput()
{
    return QFileInfo::exists(u"/run/systemd/journal/stdout"_s)
        && !QStandardPaths::findExecutable(u"systemd-cat"_s).isEmpty()
        && !QStandardPaths::findExecutable(u"journalctl"_s).isEmpty();
}

ProgramCall recordingOutput(const QString &name, const ProgramCall &call)
{
    return {.program = QStandardPaths::findExecutable(u"systemd-cat"_s),
            .arguments = QStringList{u"--identifier="_s + name, u"--"_s, call.program}
                + call.arguments};
}

Result<QString> recordedToolOutput(const QString &name, int maxLines)
{
    QProcess journal;
    journal.start(u"journalctl"_s, {u"--user"_s, u"--identifier="_s + name, u"--lines"_s,
                                    QString::number(maxLines), u"--output=short-iso"_s,
                                    u"--no-pager"_s, u"--quiet"_s});
    if (!journal.waitForFinished(kReadTimeoutMs) || journal.exitStatus() != QProcess::NormalExit
        || journal.exitCode() != 0) {
        journal.kill();
        return failure(tr("Could not read the system journal: %1")
                           .arg(QString::fromUtf8(journal.readAllStandardError()).trimmed()));
    }
    return QString::fromUtf8(journal.readAllStandardOutput());
}

} // namespace familiar::platform
