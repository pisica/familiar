#include "ui/MarkdownHighlighter.h"

#include "ui/Theme.h"

#include <QRegularExpression>

using namespace Qt::StringLiterals;

namespace familiar::ui {
namespace {

const QRegularExpression kHeading(u"^#{1,6}\\s.*$"_s);
const QRegularExpression kChecklist(u"^(\\s*[-*]\\s+)(\\[([ xX])\\])"_s);
const QRegularExpression kBullet(u"^\\s*([-*]|\\d{1,3}\\.)\\s"_s);
const QRegularExpression kTag(u"(?<![\\w#])#\\p{L}[\\p{L}\\p{N}_-]*"_s,
                              QRegularExpression::UseUnicodePropertiesOption);
const QRegularExpression kBold(u"\\*\\*[^*]+\\*\\*"_s);

} // namespace

MarkdownHighlighter::MarkdownHighlighter(QTextDocument *document) : QSyntaxHighlighter(document)
{
    m_heading.setForeground(theme::color(theme::kAccent));
    m_heading.setFontWeight(QFont::Bold);
    m_bullet.setForeground(theme::color(theme::kInfo));
    m_checkbox.setForeground(theme::color(theme::kPositive));
    m_done.setForeground(QColor(122, 122, 122));
    m_done.setFontStrikeOut(true);
    m_tag.setForeground(theme::color(theme::kTag));
    m_bold.setFontWeight(QFont::Bold);
}

void MarkdownHighlighter::highlightBlock(const QString &text)
{
    const auto apply = [this](const QRegularExpressionMatch &m, int group,
                              const QTextCharFormat &format) {
        setFormat(int(m.capturedStart(group)), int(m.capturedLength(group)), format);
    };

    if (kHeading.match(text).hasMatch()) {
        setFormat(0, int(text.size()), m_heading);
        return;
    }

    if (const QRegularExpressionMatch check = kChecklist.match(text); check.hasMatch()) {
        if (check.captured(3) != u" "_s) {
            setFormat(0, int(text.size()), m_done);
            return;
        }
        apply(check, 1, m_bullet);
        apply(check, 2, m_checkbox);
    } else if (const QRegularExpressionMatch bullet = kBullet.match(text); bullet.hasMatch()) {
        apply(bullet, 1, m_bullet);
    }

    for (auto it = kBold.globalMatch(text); it.hasNext();)
        apply(it.next(), 0, m_bold);
    for (auto it = kTag.globalMatch(text); it.hasNext();)
        apply(it.next(), 0, m_tag);
}

} // namespace familiar::ui
