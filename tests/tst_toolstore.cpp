#include "core/NoteStore.h"
#include "core/ToolStore.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using familiar::NoteStore;
using familiar::Result;
using familiar::Tool;
using familiar::ToolStore;

namespace {
const QString kGame = u"PoE 2"_s;

Tool program(const QString &name)
{
    Tool tool;
    tool.name = name;
    tool.command = u"~/tools/pob.sh"_s;
    tool.arguments = u"--flag \"two words\""_s;
    tool.startWithContext = true;
    tool.stopOnQuit = true;
    return tool;
}

Tool link(const QString &name)
{
    Tool tool;
    tool.name = name;
    tool.kind = Tool::Kind::Link;
    tool.url = u"https://poe2db.tw"_s;
    return tool;
}
} // namespace

class TestToolStore : public QObject {
    Q_OBJECT

private slots:
    void jsonRoundTrip()
    {
        const Tool p = [] {
            Tool t = program(u"PoB"_s);
            t.id = u"abc"_s;
            t.workingDirectory = u"/tmp"_s;
            return t;
        }();
        QCOMPARE(Tool::fromJson(p.toJson()), p);

        Tool l = link(u"wiki"_s);
        l.id = u"def"_s;
        QCOMPARE(Tool::fromJson(l.toJson()), l);
    }

    void upsertLoadRemove()
    {
        QTemporaryDir dir;
        NoteStore notes(dir.path());
        QVERIFY(notes.createContext(kGame));
        ToolStore tools(notes);

        QCOMPARE(tools.load(kGame)->size(), 0); // no file yet

        const Result<Tool> pob = tools.upsert(kGame, program(u"Path of Building"_s));
        QVERIFY(pob);
        QVERIFY(!pob->id.isEmpty());
        QVERIFY(tools.upsert(kGame, link(u"poe2db"_s)));

        Result<QList<Tool>> loaded = tools.load(kGame);
        QVERIFY(loaded);
        QCOMPARE(loaded->size(), 2);
        QCOMPARE(loaded->at(0), *pob);
        QCOMPARE(loaded->at(1).kind, Tool::Kind::Link);

        Tool renamed = *pob;
        renamed.name = u"PoB"_s;
        QVERIFY(tools.upsert(kGame, renamed)); // replaced by id, not added
        QVERIFY(tools.remove(kGame, loaded->at(1).id));
        loaded = tools.load(kGame);
        QCOMPARE(loaded->size(), 1);
        QCOMPARE(loaded->at(0).name, u"PoB"_s);
    }

    // A damaged tools.json must never be replaced by an empty list.
    void corruptFileIsAnErrorAndIsNotOverwritten()
    {
        QTemporaryDir dir;
        NoteStore notes(dir.path());
        QVERIFY(notes.createContext(kGame));
        ToolStore tools(notes);
        {
            QFile file(tools.toolsFile(kGame));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("{ not json");
        }
        QVERIFY(!tools.load(kGame));
        QVERIFY(!tools.upsert(kGame, link(u"x"_s)));
        QVERIFY(!tools.remove(kGame, u"x"_s));

        QFile file(tools.toolsFile(kGame));
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), QByteArray("{ not json"));
    }

    void saveRequiresTheContext()
    {
        QTemporaryDir dir;
        NoteStore notes(dir.path());
        ToolStore tools(notes);
        QVERIFY(!tools.save(u"missing"_s, {}));
    }

    void expandHome()
    {
        QCOMPARE(familiar::expandHome(u"~/x"_s), QDir::homePath() + u"/x"_s);
        QCOMPARE(familiar::expandHome(u"~"_s), QDir::homePath());
        QCOMPARE(familiar::expandHome(u"/abs/~/x"_s), u"/abs/~/x"_s);
        QCOMPARE(familiar::expandHome(u"~user/x"_s), u"~user/x"_s);
    }
};

QTEST_GUILESS_MAIN(TestToolStore)
#include "tst_toolstore.moc"
