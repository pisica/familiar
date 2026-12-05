#include "ui/PageView.h"
#include "ui/PasteConversion.h"

#include <QFont>
#include <QTest>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextFrame>
#include <QTextTable>

using namespace Qt::StringLiterals;
using familiar::ui::pageview::renderPage;

namespace {

QFont pageFont()
{
    QFont font(u"DejaVu Sans"_s);
    font.setPointSizeF(11);
    return font;
}

// What the view shows, one entry per paragraph: line breaks as "\n", list
// items prefixed "list:", headings "h<level>:", code "code:". Text inside
// tables is left out.
QStringList shown(const QString &markdown)
{
    QTextDocument document;
    renderPage(document, markdown, pageFont());
    QStringList result;
    for (QTextBlock block = document.begin(); block.isValid(); block = block.next()) {
        if (document.rootFrame() != document.frameAt(block.position()))
            continue; // in a table
        QString text = block.text();
        Q_ASSERT(!text.contains(QChar(0xE000)));
        if (text.isEmpty())
            continue; // the empty paragraph Qt keeps after a table
        text.replace(QChar::LineSeparator, u'\n');
        if (block.textList())
            text.prepend(u"list:"_s);
        else if (const int level = block.blockFormat().headingLevel())
            text.prepend(u"h%1:"_s.arg(level));
        else if (block.blockFormat().nonBreakableLines())
            text.prepend(u"code:"_s);
        result << text;
    }
    return result;
}

} // namespace

class TestPageView : public QObject {
    Q_OBJECT

private slots:
    void lineBreaksAreKept()
    {
        QCOMPARE(shown(u"Line one\nLine two\nLine three"_s),
                 QStringList{u"Line one\nLine two\nLine three"_s});
    }

    void extraBlankLinesShowAsEmptyLines()
    {
        QCOMPARE(shown(u"One\n\nTwo\n\n\n\nThree"_s),
                 (QStringList{u"One"_s, u"Two"_s, u"\u00a0"_s, u"\u00a0"_s, u"Three"_s}));
    }

    void indentationIsKept()
    {
        QCOMPARE(shown(u"Stats:\n    Critical Rate\n\tAttack"_s),
                 QStringList{u"Stats:\n\u00a0\u00a0\u00a0\u00a0Critical Rate\n"
                             "\u00a0\u00a0\u00a0\u00a0Attack"_s});
    }

    void indentedTextAloneIsNotCode()
    {
        QCOMPARE(shown(u"    indented"_s), QStringList{u"\u00a0\u00a0\u00a0\u00a0indented"_s});
    }

    void yearsDoNotStartLists()
    {
        QCOMPARE(shown(u"2024. was a good year"_s), QStringList{u"2024. was a good year"_s});
    }

    void listsStillWork()
    {
        QCOMPARE(shown(u"Intro\n- one\n- two\n\n1. first\n2. second"_s),
                 (QStringList{u"Intro"_s, u"list:one"_s, u"list:two"_s, u"list:first"_s,
                              u"list:second"_s}));
    }

    void listItemsKeepTheirLineBreaks()
    {
        QCOMPARE(shown(u"- Critical Rate\n  aim for 35%\n- Attack"_s),
                 (QStringList{u"list:Critical Rate\n\u00a0\u00a0aim for 35%"_s, u"list:Attack"_s}));
    }

    void headingsStillWork()
    {
        QCOMPARE(shown(u"# dorian\nKnight Enchanter\n## Stats"_s),
                 (QStringList{u"h1:dorian"_s, u"Knight Enchanter"_s, u"h2:Stats"_s}));
    }

    void dashesUnderTextAreADividerNotAHeading()
    {
        const QStringList view = shown(u"Text\n---\nmore"_s);
        QVERIFY(!view.contains(u"h2:Text"_s));
        QCOMPARE(view.first(), u"Text"_s);
        QCOMPARE(view.last(), u"more"_s);
    }

    void equalsUnderTextStaysText()
    {
        QCOMPARE(shown(u"Text\n==="_s), QStringList{u"Text\n==="_s});
    }

    void codeFencesAreLeftAlone()
    {
        QCOMPARE(shown(u"Code:\n```\nif x:\n    y()\n```\nAfter"_s),
                 (QStringList{u"Code:"_s, u"code:if x:"_s, u"code:    y()"_s, u"After"_s}));
    }

    void emphasisAndLinksStillWork()
    {
        QTextDocument document;
        renderPage(document, u"Save **all** the [bones](https://example.org)"_s, pageFont());
        QCOMPARE(document.toPlainText(), u"Save all the bones"_s);
    }

    void tablesStandApartFromText()
    {
        QTextDocument document;
        renderPage(document,
                   u"Abilities\n| Order | Skill |\n| --- | --- |\n| 1 | Spirit Blade |\nAfter"_s,
                   pageFont());
        QTextTable *table = nullptr;
        for (QTextFrame *frame : document.rootFrame()->childFrames())
            table = table ? table : qobject_cast<QTextTable *>(frame);
        QVERIFY(table);
        QCOMPARE(table->rows(), 2);
        QCOMPARE(table->columns(), 2);
        QCOMPARE(table->cellAt(1, 1).firstCursorPosition().block().text(), u"Spirit Blade"_s);
        QCOMPARE(shown(u"Abilities\n| a | b |\n| --- | --- |\n| 1 | 2 |\nAfter"_s),
                 (QStringList{u"Abilities"_s, u"After"_s}));
    }

    void markdownHardBreaksAreJustLineBreaks()
    {
        QCOMPARE(shown(u"one  \ntwo\\\nthree"_s), QStringList{u"one\ntwo\nthree"_s});
    }

    void pastedWebPagesShowAsOnThePage()
    {
        const QString pasted = familiar::ui::paste::htmlToPageText(
            u"<h2>Stats</h2><p>Pick these<br>in this order:</p>"
            "<ul><li>Critical Rate</li><li>Attack</li></ul>"
            "<table><tr><th>Order</th><th>Skill</th></tr>"
            "<tr><td>1</td><td>Spirit Blade</td></tr></table><p>After</p>"_s);
        QTextDocument document;
        renderPage(document, pasted, pageFont());
        QVERIFY(!document.toPlainText().contains(QChar(0xE000)));
        QCOMPARE(shown(pasted),
                 (QStringList{u"h2:Stats"_s, u"Pick these\nin this order:"_s,
                              u"list:Critical Rate"_s, u"list:Attack"_s, u"After"_s}));
    }

    void oneFontEverywhere()
    {
        QTextDocument document;
        renderPage(document,
                   u"# Title\n\nText `code` and **bold**\n\n```\nblock\n```\n\n"
                   "| a | b |\n| --- | --- |\n| 1 | 2 |"_s,
                   pageFont());
        for (QTextBlock block = document.begin(); block.isValid(); block = block.next()) {
            for (auto it = block.begin(); !it.atEnd(); ++it) {
                const QFont font = it.fragment().charFormat().font();
                QCOMPARE(font.family(), pageFont().family());
                QCOMPARE(font.pointSizeF(), pageFont().pointSizeF());
            }
        }
    }
};

QTEST_MAIN(TestPageView)
#include "tst_pageview.moc"
