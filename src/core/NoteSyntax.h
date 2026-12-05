#pragma once

#include <QRegularExpression>
#include <QString>
#include <QStringList>

#include <optional>

// The small text formats Familiar reads and writes: quick notes with #tags,
// Markdown checklist lines, and the names of tags and game contexts.
namespace familiar::syntax {

// A quick note split into its text and the #tags it was routed with.
struct ParsedNote {
    QString text;     // tags removed, whitespace collapsed
    QStringList tags; // as typed (without '#'), unique by slug, in order of appearance
};

// Splits "#dorian #builds Spirit Blade first" into its tags and its text. A tag
// starts with a letter and may contain letters, digits, '_' and '-'. It must not
// follow a word character, so "C#" and "a#b" are not tags.
[[nodiscard]] ParsedNote parseNote(const QString &input);

// The file-name form of a tag: tags match case-insensitively.
[[nodiscard]] QString slugForTag(const QString &tag);

// True if `name` can be used as a tag (and therefore as a page name).
[[nodiscard]] bool isValidTag(const QString &name);

// Removes characters that can't appear in a folder name on any supported OS
// and collapses whitespace. Returns an empty string if nothing usable is left.
[[nodiscard]] QString sanitizeContextName(const QString &name);

// "- [ ] text" or "* [x] text".
struct ChecklistLine {
    bool done = false;
    QString text;
    qsizetype markerPosition = -1; // index of the ' ' / 'x' between the brackets
};

[[nodiscard]] std::optional<ChecklistLine> parseChecklistLine(const QString &line);

// The title in a "# Title" header, if `line` is one.
[[nodiscard]] std::optional<QString> parseHeader(const QString &line);

// Matches `query` in page text, ignoring case and Markdown emphasis marks:
// "spirit blade" matches "Spirit Blade", "**Spirit** Blade" and
// "`Spirit` _Blade_". Spaces match any run of spaces. Invalid (never matches)
// for a query that is empty or only whitespace.
[[nodiscard]] QRegularExpression searchPattern(const QString &query);

} // namespace familiar::syntax
