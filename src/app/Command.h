#pragma once

#include <QString>
#include <QStringList>

#include <optional>

namespace familiar {

// What a `familiar <command>` invocation (or a hotkey) asks the running app to do.
enum class Command {
    ShowOverlay,
    HideOverlay,
    ToggleOverlay,
    QuickNote,
    MainWindow,
    Quit,
};

// The command-line spelling: "show", "hide", "toggle", "quick", "main", "quit".
[[nodiscard]] QString commandName(Command command);
[[nodiscard]] std::optional<Command> parseCommand(const QString &name);
[[nodiscard]] QStringList commandNames();

// A command plus the game context to switch to first (empty: stay).
struct Request {
    Command command = Command::ShowOverlay;
    QString context;

    friend bool operator==(const Request &, const Request &) = default;
};

} // namespace familiar
