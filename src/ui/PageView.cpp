#include "ui/PageView.h"

#include "ui/Theme.h"

#include <QFont>
#include <QRegularExpression>
#include <QStringList>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFrame>
#include <QTextTable>

using namespace Qt::StringLiterals;

namespace familiar::ui::pageview {
namespace {

enum class Kind {
    Blank,
    Text,      // ordinary text, possibly indented
    ListItem,  // "- x", "* x", "+ x", "1. x"
    Heading,   // "# x"
    Table,     // "| a | b |"
    Quote,     // "> x"
    Underline, // a line of only "-" or "=" (would turn the line above into a heading)
};

// Marks the end of a line that should break where it does. Markdown reads it
// as part of the text and joins the next line on with a space; renderPage
// then turns marker and space into a line break inside the same paragraph.
// (Markdown's own hard breaks become separate paragraphs in Qt, and separate
// bullets in lists.) A private-use character, so never in real text.
constexpr QChar kBreakMarker(0xE000);

const QRegularExpression kHeading(u"^ {0,3}#{1,6}(\\s|$)"_s);
const QRegularExpression kListItem(u"^\\s*([-*+]|\\d{1,3}[.)])(\\s|$)"_s);
const QRegularExpression kBigNumber(u"^(\\s*\\d{4,9})([.)])(\\s|$)"_s);
const QRegularExpression kUnderline(u"^ {0,3}(-+|=+)\\s*$"_s);
const QRegularExpression kQuote(u"^ {0,3}>"_s);
const QRegularExpression kFence(u"^ {0,3}(`{3,}|~{3,})"_s);

Kind kindOf(const QString &line)
{
    if (line.trimmed().isEmpty())
        return Kind::Blank;
    if (line.trimmed().startsWith(u'|'))
        return Kind::Table;
    if (kHeading.match(line).hasMatch())
        return Kind::Heading;
    if (kUnderline.match(line).hasMatch())
        return Kind::Underline;
    if (kListItem.match(line).hasMatch())
        return Kind::ListItem;
    if (kQuote.match(line).hasMatch())
        return Kind::Quote;
    return Kind::Text;
}

// Leading spaces and tabs as no-break spaces: shown as indentation, and never
// read as a code block.
QString keepIndentation(const QString &line)
{
    qsizetype i = 0;
    QString indent;
    for (; i < line.size() && (line[i] == u' ' || line[i] == u'\t'); ++i)
        indent += line[i] == u'\t' ? QString(4, QChar::Nbsp) : QString(QChar::Nbsp);
    return indent + line.mid(i);
}

// A line the next one can follow on with a line break.
bool canBreakAfter(Kind kind)
{
    return kind == Kind::Text || kind == Kind::ListItem || kind == Kind::Quote;
}

// Trailing spaces, or a single trailing backslash, are Markdown's own hard
// breaks: dropped, since every line already breaks where it ends.
QString withoutHardBreak(QString line)
{
    while (!line.isEmpty() && line.back().isSpace())
        line.chop(1);
    if (line.endsWith(u'\\') && !line.endsWith(u"\\\\"_s))
        line.chop(1);
    return line;
}

void restoreLineBreaks(QTextDocument &document)
{
    for (QTextCursor found = document.find(QString(kBreakMarker)); !found.isNull();
         found = document.find(QString(kBreakMarker), found)) {
        QTextCursor next(found);
        next.setPosition(found.selectionEnd());
        next.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
        if (next.selectedText() == u" "_s) {
            found.setPosition(found.selectionStart());
            found.setPosition(next.selectionEnd(), QTextCursor::KeepAnchor);
            found.insertText(QString(QChar::LineSeparator));
        } else {
            found.removeSelectedText(); // the next line started a block of its own
        }
    }
}

// A line that carries on the block above it, not one that starts a new block.
bool continuesBlock(Kind previous, Kind next)
{
    return next == Kind::Text || (previous == Kind::Quote && next == Kind::Quote);
}

void styleDocument(QTextDocument &document, const QFont &font)
{
    // One font everywhere: no bigger headings, no monospaced code.
    QTextCursor all(&document);
    all.select(QTextCursor::Document);
    QTextCharFormat oneFont;
    oneFont.setFontFamilies({font.family()});
    oneFont.setFontPointSize(font.pointSizeF());
    oneFont.setFontFixedPitch(false);
    oneFont.setProperty(QTextFormat::FontSizeAdjustment, 0);
    all.mergeCharFormat(oneFont);

    for (QTextBlock block = document.begin(); block.isValid(); block = block.next()) {
        if (block.blockFormat().headingLevel() == 0)
            continue;
        QTextCursor cursor(block);
        QTextBlockFormat spacing;
        spacing.setTopMargin(block.blockNumber() > 0 ? 10 : 0);
        cursor.mergeBlockFormat(spacing);
        cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        QTextCharFormat heading;
        heading.setForeground(theme::color(theme::kAccent));
        heading.setFontWeight(QFont::Bold);
        cursor.mergeCharFormat(heading);
    }

    QList<QTextFrame *> frames = document.rootFrame()->childFrames();
    while (!frames.isEmpty()) {
        QTextFrame *frame = frames.takeFirst();
        frames << frame->childFrames();
        auto *table = qobject_cast<QTextTable *>(frame);
        if (!table)
            continue;
        QTextTableFormat format = table->format();
        format.setBorder(1);
        format.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
        format.setBorderBrush(theme::color(theme::kInactive));
        format.setBorderCollapse(true);
        format.setCellSpacing(0);
        format.setCellPadding(5);
        format.setTopMargin(6);
        format.setBottomMargin(6);
        table->setFormat(format);

        QTextCharFormat bold;
        bold.setFontWeight(QFont::Bold);
        for (int column = 0; column < table->columns(); ++column) {
            const QTextTableCell cell = table->cellAt(0, column);
            QTextCursor cursor = cell.firstCursorPosition();
            cursor.setPosition(cell.lastCursorPosition().position(), QTextCursor::KeepAnchor);
            cursor.mergeCharFormat(bold);
        }
    }
}

} // namespace

QString prepareForView(const QString &markdown)
{
    QString normalised = markdown;
    normalised.replace(u"\r\n"_s, u"\n"_s);
    const QStringList lines = normalised.split(u'\n');

    QStringList out;
    QList<Kind> outKinds; // kind of each line in `out`, Blank for inserted ones
    const auto add = [&](const QString &line, Kind kind) {
        out << line;
        outKinds << kind;
    };
    const auto lastKind = [&] { return outKinds.isEmpty() ? Kind::Blank : outKinds.last(); };

    QString fence; // the opening marker while inside a fenced code block
    qsizetype blankRun = 0;
    for (const QString &line : lines) {
        if (!fence.isEmpty()) {
            add(line, Kind::Blank);
            if (line.trimmed().startsWith(fence))
                fence.clear();
            continue;
        }

        Kind kind = kindOf(line);
        if (kind == Kind::Blank) {
            ++blankRun;
            continue;
        }

        // Blank lines: one separates blocks as usual, each extra one shows as
        // an empty line.
        if (blankRun > 0 && !out.isEmpty()) {
            add(QString(), Kind::Blank);
            for (qsizetype i = 1; i < blankRun; ++i) {
                add(QString(QChar::Nbsp), Kind::Blank);
                add(QString(), Kind::Blank);
            }
        }
        blankRun = 0;

        if (const auto match = kFence.match(line); match.hasMatch()) {
            fence = match.captured(1);
            if (lastKind() != Kind::Blank)
                add(QString(), Kind::Blank);
            add(line, Kind::Blank);
            continue;
        }

        QString text = withoutHardBreak(line);
        if (kind == Kind::Underline) {
            if (text.trimmed().startsWith(u'=')) {
                text = u'\\' + text.trimmed(); // plain text, not a heading underline
                kind = Kind::Text;
            } else if (lastKind() != Kind::Blank) {
                add(QString(), Kind::Blank); // a divider, not a heading underline
            }
        } else if (kind == Kind::Text) {
            if (const auto big = kBigNumber.match(text); big.hasMatch())
                text = big.captured(1) + u'\\' + text.mid(big.capturedEnd(1));
            text = keepIndentation(text);
        }

        // Tables stand apart from the text around them.
        const bool tableEdge = (kind == Kind::Table) != (lastKind() == Kind::Table);
        if (tableEdge && lastKind() != Kind::Blank)
            add(QString(), Kind::Blank);

        // A line that follows on from the one above starts on a new line.
        if (!out.isEmpty() && canBreakAfter(lastKind()) && continuesBlock(lastKind(), kind))
            out.last() += kBreakMarker;

        add(text, kind);
    }
    return out.join(u'\n');
}

void renderPage(QTextDocument &document, const QString &markdown, const QFont &font)
{
    document.setDefaultFont(font);
    document.setMarkdown(prepareForView(markdown), QTextDocument::MarkdownDialectGitHub);
    restoreLineBreaks(document);
    styleDocument(document, font);
}

} // namespace familiar::ui::pageview
