#pragma once

#include "core/Result.h"

#include <QString>

// Moving the notes (the data folder) somewhere else, without ever being left
// with notes in neither place: copy everything, check the copy, and only then
// remove the original, file by file, each only if its copy is identical.
namespace familiar {

enum class FolderContents {
    Nothing,  // missing or empty
    Familiar, // a Familiar data folder: has notes for games
    Other,    // anything else
};

[[nodiscard]] FolderContents folderContents(const QString &path);

// Where the notes go when the user picks `chosen`: that folder if it's empty
// or already a Familiar data folder, else a "Familiar" folder inside it.
[[nodiscard]] QString dataFolderIn(const QString &chosen);

// Copies the data folder `from` to `to`, which must be empty or missing and
// not inside `from` (nor `from` inside it), and checks that every file
// arrived intact. If anything fails, `to` is left as it was.
[[nodiscard]] Result<void> copyDataFolder(const QString &from, const QString &to);

// Removes from `from` each file whose copy in `to` is identical, then the
// folders left empty. A file without an identical copy is kept, and reported.
[[nodiscard]] Result<void> removeCopiedDataFolder(const QString &from, const QString &to);

} // namespace familiar
