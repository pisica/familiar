#include "core/NoteSyntax.h"

#include <QTest>

using namespace Qt::StringLiterals;
using namespace familiar::syntax;

class TestNoteSyntax : public QObject {
    Q_OBJECT

private slots:
    void parseNote_data()
    {
        QTest::addColumn<QString>("input");
        QTest::addColumn<QString>("text");
        QTest::addColumn<QStringList>("tags");

        QTest::newRow("plain") << u"saving dragon bone"_s << u"saving dragon bone"_s
                               << QStringList{};
        QTest::newRow("leading tag")
            << u"#Dorian Knight Enchanter"_s << u"Knight Enchanter"_s << QStringList{u"Dorian"_s};
        QTest::newRow("tag anywhere") << u"use Spirit Blade #dorian first"_s
                                      << u"use Spirit Blade first"_s << QStringList{u"dorian"_s};
        QTest::newRow("several tags") << u"#dorian #builds Spirit Blade"_s << u"Spirit Blade"_s
                                      << QStringList{u"dorian"_s, u"builds"_s};
        QTest::newRow("same tag twice, any case")
            << u"#Dorian x #dorian"_s << u"x"_s << QStringList{u"Dorian"_s};
        QTest::newRow("hyphenated")
            << u"#war-table send Cullen"_s << u"send Cullen"_s << QStringList{u"war-table"_s};
        QTest::newRow("trailing hyphen dropped")
            << u"#atlas- maps"_s << u"maps"_s << QStringList{u"atlas"_s};
        QTest::newRow("C# is not a tag")
            << u"learn C# later"_s << u"learn C# later"_s << QStringList{};
        QTest::newRow("#1 is not a tag")
            << u"priority #1 item"_s << u"priority #1 item"_s << QStringList{};
        QTest::newRow("unicode") << u"#Sérah notes"_s << u"notes"_s << QStringList{u"Sérah"_s};
        QTest::newRow("only a tag") << u"#dorian"_s << QString() << QStringList{u"dorian"_s};
        QTest::newRow("whitespace collapsed") << u"  a   b  "_s << u"a b"_s << QStringList{};
    }

    void parseNote()
    {
        QFETCH(QString, input);
        QFETCH(QString, text);
        QFETCH(QStringList, tags);
        const ParsedNote note = familiar::syntax::parseNote(input);
        QCOMPARE(note.text, text);
        QCOMPARE(note.tags, tags);
    }

    void isValidTag()
    {
        QVERIFY(familiar::syntax::isValidTag(u"Dorian"_s));
        QVERIFY(familiar::syntax::isValidTag(u"war-table"_s));
        QVERIFY(familiar::syntax::isValidTag(u"tier_1"_s));
        QVERIFY(!familiar::syntax::isValidTag(u"2bad"_s));
        QVERIFY(!familiar::syntax::isValidTag(u"has space"_s));
        QVERIFY(!familiar::syntax::isValidTag(u"ends-"_s));
        QVERIFY(!familiar::syntax::isValidTag(QString()));
    }

    void sanitizeContextName()
    {
        QCOMPARE(familiar::syntax::sanitizeContextName(u"  Dragon Age: Inquisition "_s),
                 u"Dragon Age Inquisition"_s);
        QCOMPARE(familiar::syntax::sanitizeContextName(u"../etc"_s), u"etc"_s);
        QCOMPARE(familiar::syntax::sanitizeContextName(u"a/b\\c"_s), u"abc"_s);
        QCOMPARE(familiar::syntax::sanitizeContextName(u"???"_s), QString());
    }

    void parseChecklistLine()
    {
        const auto open = familiar::syntax::parseChecklistLine(u"- [ ] Farm maps"_s);
        QVERIFY(open);
        QVERIFY(!open->done);
        QCOMPARE(open->text, u"Farm maps"_s);
        QCOMPARE(open->markerPosition, 3);

        const auto done = familiar::syntax::parseChecklistLine(u"  * [X] Got it"_s);
        QVERIFY(done);
        QVERIFY(done->done);

        QVERIFY(!familiar::syntax::parseChecklistLine(u"- plain bullet"_s));
        QVERIFY(!familiar::syntax::parseChecklistLine(u"# Now"_s));
    }

    void parseHeader()
    {
        QCOMPARE(familiar::syntax::parseHeader(u"# Dorian "_s), u"Dorian"_s);
        QVERIFY(!familiar::syntax::parseHeader(u"## Sub"_s));
        QVERIFY(!familiar::syntax::parseHeader(u"text"_s));
    }

    void searchIgnoresCaseAndMarkdownMarks()
    {
        const QRegularExpression pattern = familiar::syntax::searchPattern(u" Spirit   blade "_s);
        for (const QString &text : {u"spirit blade"_s, u"**Spirit** Blade"_s, u"`Spirit` _Blade_"_s,
                                    u"~~Spirit~~ **Blade**"_s, u"Spirit\u00a0Blade"_s})
            QVERIFY2(pattern.match(text).hasMatch(), qPrintable(text));
        QVERIFY(!pattern.match(u"Spiritblade"_s).hasMatch());
        QVERIFY(!pattern.match(u"Spirit Shield"_s).hasMatch());
    }

    void searchTreatsQueryCharactersLiterally()
    {
        const QRegularExpression pattern = familiar::syntax::searchPattern(u"5% (max)"_s);
        QVERIFY(pattern.match(u"Up to 5% (max)"_s).hasMatch());
        QVERIFY(!pattern.match(u"5x max"_s).hasMatch());
    }

    void emptySearchMatchesNothing()
    {
        QVERIFY(!familiar::syntax::searchPattern(u"  "_s).match(u"anything"_s).hasMatch());
    }
};

QTEST_GUILESS_MAIN(TestNoteSyntax)
#include "tst_notesyntax.moc"
