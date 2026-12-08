#pragma once

#include "core/Result.h"

#include <QImage>
#include <QList>
#include <QString>

// The entry that starts Familiar from the desktop's applications menu, for
// users who run Familiar from a file they downloaded (an AppImage) rather
// than from an installer, which would add the entry itself.
// Implementations: linux/MenuEntryLinux.cpp (a freedesktop .desktop file);
// stub/MenuEntryStub.cpp elsewhere (not offered).
namespace familiar::platform {

[[nodiscard]] bool canAddMenuEntry();

// The file the user started: the AppImage when running from one, otherwise
// the executable.
[[nodiscard]] QString currentProgram();

[[nodiscard]] bool hasMenuEntry();

// The program the entry starts; empty if there is no entry Familiar made.
[[nodiscard]] QString menuEntryProgram();

// Adds the entry, or replaces it, so that it starts `program`. `icons` are the
// icon's sizes: the desktop picks the one that fits where it shows it.
[[nodiscard]] Result<void> addMenuEntry(const QString &program, const QList<QImage> &icons);

[[nodiscard]] Result<void> removeMenuEntry();

// If the entry starts a program that no longer exists (the AppImage was moved
// or renamed), points it at `program` instead and returns true. An entry for a
// program that still exists is left alone, even if it isn't this one.
[[nodiscard]] Result<bool> followMovedProgram(const QString &program,
                                             const QList<QImage> &icons);

// With the icon in a single size.
[[nodiscard]] inline Result<void> addMenuEntry(const QString &program, const QImage &icon)
{
    return addMenuEntry(program, QList<QImage>{icon});
}
[[nodiscard]] inline Result<bool> followMovedProgram(const QString &program, const QImage &icon)
{
    return followMovedProgram(program, QList<QImage>{icon});
}

} // namespace familiar::platform
