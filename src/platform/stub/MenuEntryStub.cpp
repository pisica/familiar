#include "platform/MenuEntry.h"

#include <QCoreApplication>

namespace familiar::platform {

bool canAddMenuEntry()
{
    return false;
}

QString currentProgram()
{
    return QCoreApplication::applicationFilePath();
}

bool hasMenuEntry()
{
    return false;
}

QString menuEntryProgram()
{
    return {};
}

Result<void> addMenuEntry(const QString &, const QList<QImage> &)
{
    return failure(QCoreApplication::translate("MenuEntry",
                                               "Adding a menu entry isn't supported here."));
}

Result<void> removeMenuEntry()
{
    return {};
}

Result<bool> followMovedProgram(const QString &, const QList<QImage> &)
{
    return false;
}

} // namespace familiar::platform
