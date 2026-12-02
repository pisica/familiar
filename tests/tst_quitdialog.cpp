#include "ui/QuitDialog.h"

#include <QCheckBox>
#include <QTest>

using namespace Qt::StringLiterals;
using familiar::RunningTool;
using familiar::ui::QuitDialog;

namespace {

RunningTool tool(const QString &id, const QString &name)
{
    return {.context = u"PoE 2"_s, .toolId = id, .name = name, .stopOnQuit = true};
}

QCheckBox *checkBox(const QuitDialog &dialog, const QString &textStart)
{
    for (QCheckBox *box : dialog.findChildren<QCheckBox *>()) {
        if (box->text().startsWith(textStart))
            return box;
    }
    return nullptr;
}

QStringList ids(const QList<RunningTool> &tools)
{
    QStringList result;
    for (const RunningTool &t : tools)
        result << t.toolId;
    return result;
}

} // namespace

class TestQuitDialog : public QObject {
    Q_OBJECT

private slots:
    void stopsEverythingByDefault()
    {
        const QuitDialog dialog({tool(u"a"_s, u"Trade"_s), tool(u"b"_s, u"Ninja"_s)}, {});
        QCOMPARE(ids(dialog.toolsToStop()), (QStringList{u"a"_s, u"b"_s}));
    }

    void keepsTickedTools()
    {
        const QuitDialog dialog({tool(u"a"_s, u"Trade"_s), tool(u"b"_s, u"Ninja"_s)}, {});
        QCheckBox *keepTrade = checkBox(dialog, u"Trade"_s);
        QVERIFY(keepTrade);
        keepTrade->setChecked(true);
        QCOMPARE(ids(dialog.toolsToStop()), QStringList{u"b"_s});
    }

    void keepAllTicksEveryToolAndFollowsThem()
    {
        const QuitDialog dialog({tool(u"a"_s, u"Trade"_s), tool(u"b"_s, u"Ninja"_s)}, {});
        QCheckBox *keepAll = checkBox(dialog, u"Keep all"_s);
        QVERIFY(keepAll);
        keepAll->click();
        QVERIFY(dialog.toolsToStop().isEmpty());

        // Un-ticking one tool un-ticks "keep all".
        checkBox(dialog, u"Ninja"_s)->setChecked(false);
        QVERIFY(!keepAll->isChecked());
        QCOMPARE(ids(dialog.toolsToStop()), QStringList{u"b"_s});
    }

    void singleToolHasNoKeepAll()
    {
        const QuitDialog dialog({tool(u"a"_s, u"Trade"_s)}, {tool(u"p"_s, u"Path of Building"_s)});
        QVERIFY(!checkBox(dialog, u"Keep all"_s));
        QCOMPARE(ids(dialog.toolsToStop()), QStringList{u"a"_s});
    }
};

QTEST_MAIN(TestQuitDialog)
#include "tst_quitdialog.moc"
