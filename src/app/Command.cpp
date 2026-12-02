#include "app/Command.h"

#include <array>
#include <utility>

using namespace Qt::StringLiterals;

namespace familiar {
namespace {

const std::array<std::pair<Command, QString>, 6> kNames{{
    {Command::ShowOverlay, u"show"_s},
    {Command::HideOverlay, u"hide"_s},
    {Command::ToggleOverlay, u"toggle"_s},
    {Command::QuickNote, u"quick"_s},
    {Command::MainWindow, u"main"_s},
    {Command::Quit, u"quit"_s},
}};

} // namespace

QString commandName(Command command)
{
    for (const auto &[c, name] : kNames) {
        if (c == command)
            return name;
    }
    Q_UNREACHABLE_RETURN(QString());
}

std::optional<Command> parseCommand(const QString &name)
{
    for (const auto &[command, n] : kNames) {
        if (n == name)
            return command;
    }
    return std::nullopt;
}

QStringList commandNames()
{
    QStringList names;
    for (const auto &entry : kNames)
        names << entry.second;
    return names;
}

} // namespace familiar
