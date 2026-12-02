#pragma once

#include <QSyntaxHighlighter>
#include <QTextCharFormat>

namespace familiar::ui {

// Light Markdown highlighting for note pages: headings, list bullets, checklist
// boxes (done items dimmed and struck through), bold text and #tags.
class MarkdownHighlighter final : public QSyntaxHighlighter {
    Q_OBJECT

public:
    explicit MarkdownHighlighter(QTextDocument *document);

protected:
    void highlightBlock(const QString &text) override;

private:
    QTextCharFormat m_heading;
    QTextCharFormat m_bullet;
    QTextCharFormat m_checkbox;
    QTextCharFormat m_done;
    QTextCharFormat m_tag;
    QTextCharFormat m_bold;
};

} // namespace familiar::ui
