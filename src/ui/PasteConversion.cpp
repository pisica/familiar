#include "ui/PasteConversion.h"

#include <QRegularExpression>
#include <QStringList>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextFrame>
#include <QTextList>
#include <QTextTable>

using namespace Qt::StringLiterals;

namespace familiar::ui::paste {
namespace {

// How a piece of output is separated from the one before it: pieces of the
// same compact kind (list items, preformatted lines, table rows) follow on
// the next line, anything else after a blank line.
enum class Kind { Paragraph, ListItem, Preformatted, TableRow };

struct Piece {
    Kind kind;
    QString text;
    const QTextList *list = nullptr; // for list items
    int listLevel = 0;               // 1 for a top-level list, 2 for one nested in it, ...
};

bool isNumbered(QTextListFormat::Style style)
{
    switch (style) {
    case QTextListFormat::ListDecimal:
    case QTextListFormat::ListLowerAlpha:
    case QTextListFormat::ListUpperAlpha:
    case QTextListFormat::ListLowerRoman:
    case QTextListFormat::ListUpperRoman:
        return true;
    default:
        return false;
    }
}

QString normaliseSpaces(QString text)
{
    text.replace(QChar::Nbsp, u' ');
    text.replace(QChar(0x202F), u' '); // narrow no-break space
    text.replace(QChar::LineSeparator, u'\n');
    text.replace(QChar::ParagraphSeparator, u'\n');
    return text;
}

bool isWebLink(const QString &href)
{
    return href.startsWith(u"http://"_s, Qt::CaseInsensitive)
        || href.startsWith(u"https://"_s, Qt::CaseInsensitive)
        || href.startsWith(u"mailto:"_s, Qt::CaseInsensitive);
}

// "[text](url)", keeping any spaces around the text outside the brackets.
QString linkMarkdown(const QString &text, const QString &href)
{
    const QString label = text.trimmed();
    if (label.isEmpty())
        return text;
    if (label == href)
        return text; // a bare URL needs no brackets
    const qsizetype lead = text.indexOf(label);
    return text.left(lead) + u'[' + label + u"]("_s + href + u')' + text.mid(lead + label.size());
}

// The text of one block: links as [text](url), images dropped, line breaks kept.
QString blockText(const QTextBlock &block)
{
    QString out;
    QString linkText;
    QString linkHref;
    const auto flushLink = [&] {
        if (!linkHref.isEmpty())
            out += linkMarkdown(linkText, linkHref);
        linkText.clear();
        linkHref.clear();
    };

    for (auto it = block.begin(); !it.atEnd(); ++it) {
        const QTextFragment fragment = it.fragment();
        if (!fragment.isValid())
            continue;
        QString text = fragment.text();
        text.remove(QChar::ObjectReplacementCharacter); // images
        const QTextCharFormat format = fragment.charFormat();
        QString href = format.isAnchor() ? format.anchorHref() : QString();
        if (!isWebLink(href))
            href.clear();
        if (href != linkHref)
            flushLink();
        if (href.isEmpty()) {
            out += text;
        } else {
            linkHref = href;
            linkText += text;
        }
    }
    flushLink();
    return normaliseSpaces(out);
}

QString trimLinesRight(const QString &text)
{
    QStringList lines = text.split(u'\n');
    for (QString &line : lines) {
        qsizetype end = line.size();
        while (end > 0 && line.at(end - 1).isSpace())
            --end;
        line.truncate(end);
    }
    return lines.join(u'\n');
}

QString trimLines(const QString &text)
{
    QStringList lines = text.split(u'\n');
    for (QString &line : lines)
        line = line.trimmed();
    return lines.join(u'\n');
}

QString escapeCell(QString text)
{
    return text.replace(u'|', u"\\|"_s);
}

class Converter {
public:
    QString convert(const QTextDocument &document)
    {
        addFrame(document.rootFrame());
        return join();
    }

private:
    void addFrame(QTextFrame *frame)
    {
        for (auto it = frame->begin(); !it.atEnd(); ++it) {
            if (QTextFrame *child = it.currentFrame()) {
                auto *table = qobject_cast<QTextTable *>(child);
                if (table && table->columns() > 1)
                    addTable(table);
                else
                    addFrame(child); // other frames, and one-column (layout) tables
            } else {
                addBlock(it.currentBlock());
            }
        }
    }

    void addBlock(const QTextBlock &block)
    {
        const QTextBlockFormat format = block.blockFormat();
        if (format.nonBreakableLines()) { // <pre> and white-space: pre
            m_pieces.append({Kind::Preformatted, trimLinesRight(blockText(block))});
            return;
        }

        const QString text = trimLines(blockText(block)).trimmed();
        if (text.isEmpty())
            return;

        if (QTextList *list = block.textList()) {
            const QTextListFormat listFormat = list->format();
            const int level = std::max(1, listFormat.indent());
            const QString indent(2 * (level - 1), u' ');
            const QString marker = isNumbered(listFormat.style()) ? list->itemText(block) : u"-"_s;
            QString item = text;
            item.replace(u'\n', u'\n' + indent + QString(marker.size() + 1, u' '));
            m_pieces.append({Kind::ListItem, indent + marker + u' ' + item, list, level});
            return;
        }

        if (const int level = format.headingLevel(); level >= 1 && level <= 6) {
            m_pieces.append({Kind::Paragraph,
                             QString(level, u'#') + u' ' + QString(text).replace(u'\n', u' ')});
            return;
        }
        m_pieces.append({Kind::Paragraph, text});
    }

    void addTable(QTextTable *table)
    {
        bool headerDone = false;
        for (int row = 0; row < table->rows(); ++row) {
            QStringList cells;
            bool anyText = false;
            for (int column = 0; column < table->columns(); ++column) {
                const QTextTableCell cell = table->cellAt(row, column);
                if (cell.row() != row || cell.column() != column)
                    continue; // covered by a cell spanning rows or columns
                const QString text = cellText(cell);
                anyText = anyText || !text.isEmpty();
                cells << escapeCell(text);
            }
            if (!anyText)
                continue;
            m_pieces.append({Kind::TableRow, u"| "_s + cells.join(u" | "_s) + u" |"_s});
            if (!headerDone) {
                headerDone = true;
                QStringList rule(table->columns(), u"---"_s);
                m_pieces.append({Kind::TableRow, u"| "_s + rule.join(u" | "_s) + u" |"_s});
            }
        }
    }

    static QString cellText(const QTextTableCell &cell)
    {
        QStringList parts;
        for (auto it = cell.begin(); !it.atEnd(); ++it) {
            if (QTextFrame *frame = it.currentFrame())
                parts << frameText(frame);
            else
                parts << blockText(it.currentBlock());
        }
        return parts.join(u' ').simplified();
    }

    // All text in a frame (a table nested in a cell), flattened.
    static QString frameText(QTextFrame *frame)
    {
        QStringList parts;
        for (auto it = frame->begin(); !it.atEnd(); ++it) {
            if (QTextFrame *child = it.currentFrame())
                parts << frameText(child);
            else
                parts << blockText(it.currentBlock());
        }
        return parts.join(u' ');
    }

    QString join() const
    {
        // Blank preformatted lines are kept inside a code block, not at its ends.
        qsizetype first = 0;
        qsizetype last = m_pieces.size() - 1;
        while (first <= last && m_pieces[first].text.trimmed().isEmpty())
            ++first;
        while (last >= first && m_pieces[last].text.trimmed().isEmpty())
            --last;

        QString out;
        for (qsizetype i = first; i <= last; ++i) {
            const Piece &piece = m_pieces[i];
            if (i > first) {
                const Piece &previous = m_pieces[i - 1];
                bool compact = piece.kind == previous.kind && piece.kind != Kind::Paragraph;
                // Two separate top-level lists in a row stay apart.
                if (compact && piece.kind == Kind::ListItem && piece.list != previous.list
                    && piece.listLevel == 1 && previous.listLevel == 1)
                    compact = false;
                out += compact ? u"\n"_s : u"\n\n"_s;
            }
            out += piece.text;
        }
        static const QRegularExpression extraBlankLines(u"\n{3,}"_s);
        out.replace(extraBlankLines, u"\n\n"_s);
        return out;
    }

    QList<Piece> m_pieces;
};

QString tableRow(const QString &line)
{
    QStringList cells = line.trimmed().split(u'\t');
    for (QString &cell : cells)
        cell = escapeCell(cell.trimmed());
    return u"| "_s + cells.join(u" | "_s) + u" |"_s;
}

bool isTabbedRow(const QString &line)
{
    return line.trimmed().contains(u'\t');
}

} // namespace

QString htmlToPageText(const QString &html)
{
    QTextDocument document;
    document.setHtml(html);
    return Converter().convert(document);
}

QString tidyPlainText(const QString &text)
{
    QString normalised = text;
    normalised.replace(u"\r\n"_s, u"\n"_s);
    normalised.replace(u'\r', u'\n');
    const QStringList lines = normaliseSpaces(normalised).split(u'\n');

    QStringList out;
    for (qsizetype i = 0; i < lines.size();) {
        // A run of two or more tab-separated lines is a table.
        qsizetype end = i;
        while (end < lines.size() && isTabbedRow(lines[end]))
            ++end;
        if (end - i < 2) {
            out << lines[i++];
            continue;
        }
        qsizetype columns = 0;
        for (qsizetype j = i; j < end; ++j)
            columns = std::max(columns, lines[j].trimmed().count(u'\t') + 1);
        out << tableRow(lines[i]);
        out << u"| "_s + QStringList(columns, u"---"_s).join(u" | "_s) + u" |"_s;
        for (qsizetype j = i + 1; j < end; ++j)
            out << tableRow(lines[j]);
        i = end;
    }
    return out.join(u'\n');
}

} // namespace familiar::ui::paste
