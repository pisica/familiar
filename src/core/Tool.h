#pragma once

#include <QJsonObject>
#include <QString>

namespace familiar {

// A companion app (Path of Building, a trade tool, ...) or a link (wiki, build
// site) that belongs to a game context. The game itself is never a tool.
struct Tool {
    enum class Kind { Program, Link };

    QString id;
    QString name;
    Kind kind = Kind::Program;

    // Kind::Program
    QString command;          // executable, AppImage or script; may start with '~'
    QString arguments;        // split like a shell command line
    QString workingDirectory; // empty: the program's folder
    bool stopOnQuit = false;  // stop it when Familiar quits

    // Kind::Link
    QString url;

    bool startWithContext = false; // start/open it when its context is selected

    [[nodiscard]] bool isProgram() const { return kind == Kind::Program; }
    [[nodiscard]] bool isLink() const { return kind == Kind::Link; }

    [[nodiscard]] QJsonObject toJson() const;
    [[nodiscard]] static Tool fromJson(const QJsonObject &json);

    friend bool operator==(const Tool &, const Tool &) = default;
};

// "~/x" -> "/home/me/x"; other paths are returned unchanged.
[[nodiscard]] QString expandHome(const QString &path);

} // namespace familiar
