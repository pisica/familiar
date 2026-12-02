#pragma once

#include <QString>

class QLabel;
class QListWidget;
class QWidget;

// Small widget helpers shared by the main window's panels.
namespace familiar::ui {

// An upper-case section heading ("TOOLS", "PAGES").
[[nodiscard]] QLabel *sectionLabel(const QString &text, QWidget *parent);

// A rich-text label that may be narrower than its text (clipped, with the full
// text as tooltip), so long names never force a horizontal scrollbar.
[[nodiscard]] QLabel *elidingRichLabel(const QString &html, QWidget *parent);

// Sizes a list to its rows (at most `maxRows`) instead of letting it stretch.
void fitListToRows(QListWidget *list, int maxRows);

} // namespace familiar::ui
