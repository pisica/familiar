#include "ui/PasteConversion.h"

#include <QTest>

using namespace Qt::StringLiterals;
using familiar::ui::paste::htmlToPageText;
using familiar::ui::paste::tidyPlainText;

class TestPasteConversion : public QObject {
    Q_OBJECT

private slots:
    void paragraphsAreSeparatedByBlankLines()
    {
        QCOMPARE(htmlToPageText(u"<p>First   paragraph\nwrapped.</p><p>Second.</p>"_s),
                 u"First paragraph wrapped.\n\nSecond."_s);
    }

    void lineBreaksAreKept()
    {
        QCOMPARE(htmlToPageText(u"<p>One<br>Two<br>  Three</p>"_s), u"One\nTwo\nThree"_s);
    }

    void browserClipboardWrapperIsIgnored()
    {
        const QString html = u"<meta http-equiv=\"content-type\" content=\"text/html; "
                             "charset=utf-8\"><html><body><!--StartFragment--><div>Hello</div>"
                             "<div>World</div><!--EndFragment--></body></html>"_s;
        QCOMPARE(htmlToPageText(html), u"Hello\n\nWorld"_s);
    }

    void headingsGetHashes()
    {
        QCOMPARE(htmlToPageText(u"<h2>Stats and Attributes</h2><p>Text</p>"_s),
                 u"## Stats and Attributes\n\nText"_s);
    }

    void bulletAndNumberedLists()
    {
        QCOMPARE(htmlToPageText(u"<p>Intro</p><ul><li>Critical Rate</li><li>Attack</li></ul>"
                                "<ol><li>First</li><li>Second</li></ol><p>After</p>"_s),
                 u"Intro\n\n- Critical Rate\n- Attack\n\n1. First\n2. Second\n\nAfter"_s);
    }

    void nestedListsAreIndented()
    {
        QCOMPARE(htmlToPageText(u"<ul><li>Outer<ul><li>Inner</li></ul></li><li>Next</li></ul>"_s),
                 u"- Outer\n  - Inner\n- Next"_s);
    }

    void numberedListKeepsItsStart()
    {
        QCOMPARE(htmlToPageText(u"<ol start=\"4\"><li>Four</li><li>Five</li></ol>"_s),
                 u"4. Four\n5. Five"_s);
    }

    void tableRowsUsePipes()
    {
        const QString html = u"<table><tr><th>Order</th><th>Skill</th><th>Description</th></tr>"
                             "<tr><td>1</td><td><img src=\"x.png\" alt=\"Spirit Blade icon\">"
                             "Spirit Blade</td><td>Use it often.</td></tr>"
                             "<tr><td>2</td><td>Fade Shield</td><td>A | B</td></tr></table>"_s;
        QCOMPARE(htmlToPageText(html),
                 u"| Order | Skill | Description |\n"
                 "| --- | --- | --- |\n"
                 "| 1 | Spirit Blade | Use it often. |\n"
                 "| 2 | Fade Shield | A \\| B |"_s);
    }

    void tableCellParagraphsAreJoined()
    {
        QCOMPARE(htmlToPageText(u"<table><tr><td><p>a</p><p>b</p></td><td>c</td></tr></table>"_s),
                 u"| a b | c |\n| --- | --- |"_s);
    }

    void spannedCellsAppearOnce()
    {
        QCOMPARE(htmlToPageText(u"<table><tr><td colspan=\"2\">Wide</td></tr>"
                                "<tr><td>a</td><td>b</td></tr></table>"_s),
                 u"| Wide |\n| --- | --- |\n| a | b |"_s);
    }

    void oneColumnLayoutTablesAreFlattened()
    {
        QCOMPARE(htmlToPageText(u"<table><tr><td><p>Just</p><p>content</p></td></tr></table>"_s),
                 u"Just\n\ncontent"_s);
    }

    void linksBecomeMarkdown()
    {
        QCOMPARE(htmlToPageText(u"<p>See <a href=\"https://example.org/wiki\">the wiki</a> "
                                "or <a href=\"#top\">top</a>.</p>"_s),
                 u"See [the wiki](https://example.org/wiki) or top."_s);
    }

    void bareUrlLinksStayBare()
    {
        QCOMPARE(
            htmlToPageText(u"<p><a href=\"https://example.org\">https://example.org</a></p>"_s),
            u"https://example.org"_s);
    }

    void imagesAndStylingAreDropped()
    {
        QCOMPARE(htmlToPageText(u"<p><img src=\"a.png\" alt=\"icon\"><b>Bold</b> and "
                                "<span style=\"color:red\">red</span></p>"_s),
                 u"Bold and red"_s);
    }

    void nonBreakingSpacesBecomeSpaces()
    {
        QCOMPARE(htmlToPageText(u"<p>a&nbsp;b</p>"_s), u"a b"_s);
    }

    void preformattedTextKeepsSpacing()
    {
        QCOMPARE(htmlToPageText(u"<p>Code:</p><pre>if x:\n    y()\n\nz()</pre><p>Done</p>"_s),
                 u"Code:\n\nif x:\n    y()\n\nz()\n\nDone"_s);
    }

    void editorStyleLineDivsAreNotDoubleSpaced()
    {
        // Code editors copy each line as a <div> inside a white-space: pre container.
        QCOMPARE(htmlToPageText(u"<div style=\"white-space: pre;\"><div><span>a = 1</span></div>"
                                "<div><span>  b = 2</span></div></div>"_s),
                 u"a = 1\n  b = 2"_s);
    }

    void stylesAndScriptsAreNotText()
    {
        QCOMPARE(htmlToPageText(u"<style>p { color: red; }</style><script>var x = 1;</script>"
                                "<p>Visible</p>"_s),
                 u"Visible"_s);
    }

    void emptyHtmlGivesEmptyText()
    {
        QCOMPARE(htmlToPageText(u"<img src=\"a.png\">"_s), QString());
    }

    void plainTextIsLeftAlone()
    {
        const QString text = u"Para one\n\n    indented line\nlast"_s;
        QCOMPARE(tidyPlainText(text), text);
    }

    void plainTextLineEndingsAndSpacesAreNormalised()
    {
        QCOMPARE(tidyPlainText(u"a\r\nb\rc\u00a0d"_s), u"a\nb\nc d"_s);
    }

    void plainTabbedRowsBecomeATable()
    {
        QCOMPARE(tidyPlainText(u"Abilities\nOrder\tSkill\tDescription\n1\tSpirit Blade\tOften\n"
                               "2\tFade Shield\n\nAfter"_s),
                 u"Abilities\n"
                 "| Order | Skill | Description |\n"
                 "| --- | --- | --- |\n"
                 "| 1 | Spirit Blade | Often |\n"
                 "| 2 | Fade Shield |\n"
                 "\nAfter"_s);
    }

    void singleTabbedLineIsNotATable()
    {
        const QString text = u"Name\tValue\nplain"_s;
        QCOMPARE(tidyPlainText(text), text);
    }
};

QTEST_MAIN(TestPasteConversion)
#include "tst_pasteconversion.moc"
