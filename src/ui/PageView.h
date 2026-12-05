#pragma once

#include <QString>

class QFont;
class QTextDocument;

namespace familiar::ui::pageview {

// Adjusts page Markdown so the formatted view keeps the text laid out as it
// was typed, while headings, lists, tables, links, emphasis and code keep
// working:
// - every line break is kept, and extra blank lines show as empty lines
// - leading spaces show as indentation (and never start a code block)
// - only "1." to "999." start a numbered list, so "2024. was ..." stays text
// - "---" or "===" under a line of text never turns that line into a heading
// Text inside ``` / ~~~ code fences is left alone.
[[nodiscard]] QString prepareForView(const QString &markdown);

// Fills `document` with the page formatted, in one font: `font`, in its size,
// everywhere (headings are bold and coloured, not bigger; code is not
// monospaced). Tables get thin borders and a bold header row.
void renderPage(QTextDocument &document, const QString &markdown, const QFont &font);

} // namespace familiar::ui::pageview
