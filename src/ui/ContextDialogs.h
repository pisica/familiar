#pragma once

#include <QString>

#include <optional>

class QWidget;

namespace familiar {
class NoteStore;
}

// Dialogs for creating game contexts, shared by the main window and the tray menu.
namespace familiar::ui {

// Asks for a game name and creates the context. Returns its stored name, or
// nothing if the user cancelled (errors are shown to the user).
[[nodiscard]] std::optional<QString> promptNewContext(QWidget *parent, NoteStore &notes);

} // namespace familiar::ui
