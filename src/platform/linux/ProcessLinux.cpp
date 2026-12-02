#include "platform/Process.h"

#include <QByteArrayList>
#include <QFile>
#include <QString>

#include <csignal>
#include <sys/types.h>
#include <unistd.h>

namespace familiar::platform {

ProcessToken processToken(qint64 pid)
{
    if (pid <= 0)
        return 0;
    QFile stat(QStringLiteral("/proc/%1/stat").arg(pid));
    if (!stat.open(QIODevice::ReadOnly))
        return 0;

    // "pid (comm) state ppid ... starttime ...": comm may contain spaces and
    // parentheses, so fields are counted from the last ')'.
    const QByteArray line = stat.readAll();
    const qsizetype commEnd = line.lastIndexOf(')');
    if (commEnd < 0)
        return 0;
    const QByteArrayList fields = line.mid(commEnd + 2).split(' ');
    constexpr qsizetype kStateField = 0;      // field 3 of stat(5)
    constexpr qsizetype kStartTimeField = 19; // field 22 of stat(5)
    if (fields.size() <= kStartTimeField)
        return 0;
    const QByteArray &state = fields[kStateField];
    if (state == "Z" || state == "X") // zombie or dead
        return 0;
    return fields[kStartTimeField].toULongLong();
}

void terminateProcessTree(qint64 pid, Termination termination)
{
    if (pid <= 0)
        return;
    const int signal = termination == Termination::Forced ? SIGKILL : SIGTERM;
    // Detached processes run in their own session: signal the whole process
    // group so launcher scripts take their children with them. Never signal our
    // own group, nor init's.
    const pid_t group = ::getpgid(static_cast<pid_t>(pid));
    if (group > 1 && group != ::getpgid(0) && ::kill(-group, signal) == 0)
        return;
    ::kill(static_cast<pid_t>(pid), signal);
}

} // namespace familiar::platform
