#include "ui/DebugCapture.h"

#include <QPointer>
#include <QTimer>
#include <QWidget>

namespace familiar::ui::debug {
namespace {

QString captureDir()
{
    return qEnvironmentVariable("FAMILIAR_DEBUG_GRAB");
}

} // namespace

bool captureEnabled()
{
    return !captureDir().isEmpty();
}

void captureLater(QWidget *widget, const QString &fileName, std::chrono::milliseconds delay,
                  std::function<void()> then)
{
    if (!captureEnabled() || !widget)
        return;
    QTimer::singleShot(delay, widget,
                       [target = QPointer<QWidget>(widget), fileName, then = std::move(then)] {
                           if (target)
                               target->grab().save(captureDir() + u'/' + fileName);
                           if (then)
                               then();
                       });
}

} // namespace familiar::ui::debug
