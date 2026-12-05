#include "ui/ErrorMessage.h"

#include "app/Logging.h"

#include <QMessageBox>

namespace familiar::ui {

void showError(QWidget *parent, const QString &title, const QString &message)
{
    qCWarning(lcUi).noquote() << title + u": " + message;
    QMessageBox::warning(parent, title, message);
}

} // namespace familiar::ui
