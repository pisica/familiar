#include "app/ToolLauncher.h"

#include "app/ToolRunner.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QUrl>

namespace familiar {

Result<> launchTool(ToolRunner &runner, const QString &context, const Tool &tool)
{
    if (tool.isProgram())
        return runner.start(context, tool);

    const QUrl url = QUrl::fromUserInput(tool.url.trimmed());
    if (tool.url.trimmed().isEmpty() || !url.isValid())
        return failure(
            QCoreApplication::translate("familiar::ToolLauncher", "“%1” has no valid link.")
                .arg(tool.name));
    if (!QDesktopServices::openUrl(url))
        return failure(QCoreApplication::translate("familiar::ToolLauncher", "Could not open %1.")
                           .arg(url.toDisplayString()));
    return {};
}

} // namespace familiar
