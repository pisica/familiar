#include "app/Command.h"

#include <QTest>

using namespace Qt::StringLiterals;
using familiar::Command;

class TestCommand : public QObject {
    Q_OBJECT

private slots:
    void namesRoundTrip()
    {
        for (const Command command :
             {Command::ShowOverlay, Command::HideOverlay, Command::ToggleOverlay,
              Command::QuickNote, Command::MainWindow, Command::Quit}) {
            QCOMPARE(familiar::parseCommand(familiar::commandName(command)), command);
        }
        QCOMPARE(familiar::commandNames().size(), 6);
    }

    void commandLineSpellings()
    {
        QCOMPARE(familiar::parseCommand(u"quick"_s), Command::QuickNote);
        QCOMPARE(familiar::parseCommand(u"main"_s), Command::MainWindow);
        QCOMPARE(familiar::parseCommand(u"show"_s), Command::ShowOverlay);
        QVERIFY(!familiar::parseCommand(u"Quick"_s));
        QVERIFY(!familiar::parseCommand(u"bogus"_s));
        QVERIFY(!familiar::parseCommand(QString()));
    }
};

QTEST_GUILESS_MAIN(TestCommand)
#include "tst_command.moc"
