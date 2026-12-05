#pragma once

#include <QString>

class QWidget;

namespace familiar::ui {

// Shows `message` in a warning box titled `title`, and logs it, so errors the
// user saw can still be found in the log afterwards.
void showError(QWidget *parent, const QString &title, const QString &message);

} // namespace familiar::ui
