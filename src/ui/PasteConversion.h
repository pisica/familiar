#pragma once

#include <QString>

namespace familiar::ui::paste {

// Turns HTML from the clipboard into page text: one paragraph per line with a
// blank line between paragraphs, "- " / "1. " list items, "#" headings,
// "| a | b |" table rows and [text](url) links. Images and styling (bold,
// colours, fonts) are dropped.
QString htmlToPageText(const QString &html);

// Tidies clipboard plain text: normalises line endings and non-breaking
// spaces, and turns runs of tab-separated lines (how browsers copy table rows)
// into "| a | b |" table rows.
QString tidyPlainText(const QString &text);

} // namespace familiar::ui::paste
