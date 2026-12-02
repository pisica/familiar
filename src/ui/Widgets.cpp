#include "ui/Widgets.h"

#include "ui/Theme.h"

#include <QLabel>
#include <QListWidget>
#include <QTextDocumentFragment>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace familiar::ui {

QLabel *sectionLabel(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setStyleSheet(u"font-weight: 600; letter-spacing: 1px; padding-top: 6px; "_s
                         + theme::textColor(theme::kMuted));
    return label;
}

QLabel *elidingRichLabel(const QString &html, QWidget *parent)
{
    auto *label = new QLabel(html, parent);
    label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    label->setToolTip(QTextDocumentFragment::fromHtml(html).toPlainText());
    return label;
}

void fitListToRows(QListWidget *list, int maxRows)
{
    int height = 0;
    for (int row = 0; row < std::min(list->count(), maxRows); ++row)
        height += list->sizeHintForRow(row);
    list->setFixedHeight(height + 2 * list->frameWidth() + 2);
}

} // namespace familiar::ui
