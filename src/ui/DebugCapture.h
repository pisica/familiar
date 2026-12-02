#pragma once

#include <QString>

#include <chrono>
#include <functional>

class QWidget;

// Developer aid: with FAMILIAR_DEBUG_GRAB=<dir> set, windows are saved as PNG
// images shortly after they open. Combined with QT_QPA_PLATFORM=offscreen this
// lets UI changes be checked without a screen. Does nothing when unset.
namespace familiar::ui::debug {

[[nodiscard]] bool captureEnabled();

// Saves `widget` as <dir>/<fileName> after `delay`, then runs `then` (if given).
void captureLater(QWidget *widget, const QString &fileName, std::chrono::milliseconds delay,
                  std::function<void()> then = {});

} // namespace familiar::ui::debug
