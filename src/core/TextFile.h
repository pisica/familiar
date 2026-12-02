#pragma once

#include "core/Result.h"

#include <QString>
#include <QStringList>

// UTF-8 text file helpers. write()/writeLines() are atomic (write a temporary
// file, then rename), so a crash never leaves a half-rewritten page behind;
// appendLine() appends in place, which can at worst lose the line being added.
namespace familiar::textfile {

// The file's contents, or an empty string if it doesn't exist or can't be read.
[[nodiscard]] QString read(const QString &path);

// The file's lines, without the empty "line" after a final newline.
[[nodiscard]] QStringList readLines(const QString &path);

// Replaces the file's contents; ensures non-empty text ends with a newline.
[[nodiscard]] Result<> write(const QString &path, const QString &text);
[[nodiscard]] Result<> writeLines(const QString &path, const QStringList &lines);

// Appends one line. A new file starts with `header` and a blank line.
[[nodiscard]] Result<> appendLine(const QString &path, const QString &line, const QString &header);

} // namespace familiar::textfile
