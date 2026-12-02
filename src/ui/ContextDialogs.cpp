#include "ui/ContextDialogs.h"

#include "core/NoteStore.h"

#include <QCoreApplication>
#include <QInputDialog>
#include <QMessageBox>

namespace familiar::ui {
namespace {

// Translation context for the free functions in this file.
struct ContextDialogs {
    Q_DECLARE_TR_FUNCTIONS(familiar::ui::ContextDialogs)
};

} // namespace

std::optional<QString> promptNewContext(QWidget *parent, NoteStore &notes)
{
    const QString title = ContextDialogs::tr("New game");
    bool ok = false;
    const QString name = QInputDialog::getText(parent, title, ContextDialogs::tr("Game name:"),
                                               QLineEdit::Normal, {}, &ok);
    if (!ok || name.trimmed().isEmpty())
        return std::nullopt;

    const Result<QString> created = notes.createContext(name);
    if (!created) {
        QMessageBox::warning(parent, title, created.error());
        return std::nullopt;
    }
    return *created;
}

} // namespace familiar::ui
