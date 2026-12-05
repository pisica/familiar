// Starts real processes (`sleep`), so it is Linux-only like the process backend.
#include "app/ToolRunner.h"
#include "platform/Process.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QScopeGuard>
#include <QSet>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUuid>

#include <memory>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;
using familiar::RunningTool;
using familiar::Tool;
using familiar::ToolRunner;

namespace {

Tool sleeper(const QString &id, const QString &name, const QString &seconds = u"30"_s)
{
    Tool tool;
    tool.id = id;
    tool.name = name;
    tool.command = u"sleep"_s;
    tool.arguments = seconds;
    tool.stopOnQuit = true;
    return tool;
}

} // namespace

class TestToolRunner : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<ToolRunner> m_runner;

    ToolRunner &runner() { return *m_runner; }

private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        m_runner = std::make_unique<ToolRunner>(m_dir->path());
    }

    // Kill whatever a test started, even if it failed half-way.
    void cleanup()
    {
        for (const RunningTool &tool : m_runner->running())
            familiar::platform::terminateProcessTree(tool.pid,
                                                     familiar::platform::Termination::Forced);
        m_runner.reset();
        m_dir.reset();
    }

    void startTrackRenameStop()
    {
        const auto started = runner().start(u"PoE"_s, sleeper(u"a"_s, u"Trade"_s));
        // QVERIFY2 evaluates its message eagerly: only touch error() on failure.
        QVERIFY2(started.has_value(), started ? "" : qPrintable(started.error()));
        QVERIFY(runner().isRunning(u"PoE"_s, u"a"_s));
        // Starting it again while it runs doesn't start a second copy.
        QVERIFY(runner().start(u"PoE"_s, sleeper(u"a"_s, u"Trade"_s)));
        QCOMPARE(runner().running().size(), 1);

        const RunningTool tool = runner().running().first();
        QCOMPARE(tool.name, u"Trade"_s);
        QVERIFY(tool.stopOnQuit);
        QVERIFY(tool.pid > 0);
        QVERIFY(tool.token != 0);

        // Renaming the context keeps tracking the same process.
        runner().renameContext(u"PoE"_s, u"Path of Exile"_s);
        QVERIFY(!runner().isRunning(u"PoE"_s, u"a"_s));
        QVERIFY(runner().isRunning(u"Path of Exile"_s, u"a"_s));
        QCOMPARE(runner().running().first().pid, tool.pid);

        // An edited name and settings reach the running entry.
        Tool edited = sleeper(u"a"_s, u"Trade tool"_s);
        edited.stopOnQuit = false;
        runner().updateTool(u"Path of Exile"_s, edited);
        QCOMPARE(runner().running().first().name, u"Trade tool"_s);
        QVERIFY(!runner().running().first().stopOnQuit);

        // A new runner (Familiar restarted) picks the tool up from running.json.
        {
            const ToolRunner restarted(m_dir->path());
            QVERIFY(restarted.isRunning(u"Path of Exile"_s, u"a"_s));
            QCOMPARE(restarted.running().first().name, u"Trade tool"_s);
        }

        QSignalSpy changed(m_runner.get(), &ToolRunner::changed);
        runner().stop(u"Path of Exile"_s, u"a"_s);
        QTRY_VERIFY_WITH_TIMEOUT(!runner().isRunning(u"Path of Exile"_s, u"a"_s), 5000);
        QVERIFY(changed.count() >= 1);
    }

    void noticesAToolThatExitedOnItsOwn()
    {
        QVERIFY(runner().start(u"G"_s, sleeper(u"q"_s, u"Quick"_s, u"0.2"_s)));
        QTRY_VERIFY_WITH_TIMEOUT(!runner().isRunning(u"G"_s, u"q"_s), 6000);
    }

    void quitStopsOnlyToolsMarkedStopOnQuit()
    {
        Tool keep = sleeper(u"k"_s, u"Keep"_s);
        keep.stopOnQuit = false;
        QVERIFY(runner().start(u"G"_s, keep));
        QVERIFY(runner().start(u"G"_s, sleeper(u"s"_s, u"Stop"_s)));

        const QList<RunningTool> toStop = runner().toolsToStopOnQuit();
        QCOMPARE(toStop.size(), 1);
        QCOMPARE(toStop.first().toolId, u"s"_s);

        runner().stopAndWait(toStop, 2s);
        QVERIFY(!runner().isRunning(u"G"_s, u"s"_s));
        QVERIFY(runner().isRunning(u"G"_s, u"k"_s));
    }

    // A tool that ignores the polite stop request is killed after the grace period.
    void quitKillsToolsThatIgnoreTheStopRequest()
    {
        Tool stubborn;
        stubborn.id = u"x"_s;
        stubborn.name = u"Stubborn"_s;
        stubborn.command = u"sh"_s;
        // SIG_IGN is inherited across exec, so `sleep` ignores SIGTERM too.
        stubborn.arguments = u"-c \"trap '' TERM; sleep 30\""_s;
        QVERIFY(runner().start(u"G"_s, stubborn));
        QTest::qWait(200); // let the shell install its trap

        QElapsedTimer timer;
        timer.start();
        runner().stopAndWait(runner().running(), 500ms);
        QVERIFY(!runner().isRunning(u"G"_s, u"x"_s));
        QVERIFY(timer.elapsed() >= 450); // it waited for the grace period...
        QVERIFY(timer.elapsed() < 3000); // ...and then didn't hang
    }

    // running.json names a pid that now belongs to a different process (e.g. after
    // a reboot): the entry must be dropped and that process never signalled.
    void neverSignalsAProcessItDidNotStart()
    {
        qint64 strangerPid = 0;
        QVERIFY(QProcess::startDetached(u"sleep"_s, {u"30"_s}, {}, &strangerPid));
        const auto killStranger = qScopeGuard([&] {
            familiar::platform::terminateProcessTree(strangerPid,
                                                     familiar::platform::Termination::Forced);
        });
        QVERIFY(familiar::platform::processToken(strangerPid) != 0);

        const QJsonObject stale{{u"G/x"_s,
                                 QJsonObject{{u"name"_s, u"Old tool"_s},
                                             {u"pid"_s, strangerPid},
                                             {u"token"_s, u"12345"_s}}}};
        QFile file(m_dir->filePath(u"running.json"_s));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QJsonDocument(stale).toJson());
        file.close();

        ToolRunner restarted(m_dir->path());
        QVERIFY(!restarted.isRunning(u"G"_s, u"x"_s));
        restarted.stop(u"G"_s, u"x"_s);
        QTest::qWait(300);
        QVERIFY(familiar::platform::processToken(strangerPid) != 0); // still alive
        QVERIFY(!familiar::platform::isSameProcessRunning(strangerPid, 0));
    }

    void explainsWhyAProgramCantStart()
    {
        auto missing = familiar::resolveExecutable(m_dir->path() + u"/nope.AppImage"_s);
        QVERIFY(!missing);

        auto notOnPath = familiar::resolveExecutable(u"no-such-program-xyz"_s);
        QVERIFY(!notOnPath);

        QFile script(m_dir->filePath(u"script.sh"_s));
        QVERIFY(script.open(QIODevice::WriteOnly));
        script.write("#!/bin/sh\n");
        script.close();
        auto notExecutable = familiar::resolveExecutable(script.fileName());
        QVERIFY(!notExecutable);
        // Each problem is explained differently, so the user knows what to fix.
        QCOMPARE(QSet<QString>({missing.error(), notOnPath.error(), notExecutable.error()}).size(),
                 3);

        QVERIFY(!familiar::resolveExecutable(u"   "_s));
        QVERIFY(familiar::resolveExecutable(u"sleep"_s));

        Tool broken = sleeper(u"b"_s, u"Broken"_s);
        broken.command = script.fileName();
        QVERIFY(!runner().start(u"G"_s, broken));
        QVERIFY(runner().running().isEmpty());
    }

    // By default a tool's output isn't kept anywhere: a tool can outlive
    // Familiar, so a file of its output could grow without limit.
    void toolOutputIsNotKeptByDefault()
    {
        ToolRunner &fresh = runner();
        QVERIFY(!fresh.recordsOutput()); // off at every start
        Tool talker;
        talker.id = u"t"_s;
        talker.name = u"Talker"_s;
        talker.command = u"sh"_s;
        talker.arguments = u"-c \"echo out; echo err >&2\""_s;

        QVERIFY(fresh.start(u"G"_s, talker));
        QTRY_VERIFY_WITH_TIMEOUT(!fresh.isRunning(u"G"_s, u"t"_s), 6000);
        QCOMPARE(QDir(m_dir->path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot),
                 QStringList{u"running.json"_s});
    }

    // Turned on, what a tool prints is recorded where the system keeps it
    // small (the journal), and can be read back; the tool is still tracked.
    void recordedOutputCanBeReadBack()
    {
        if (!ToolRunner::canRecordOutput())
            QSKIP("No system journal to record to here.");
        runner().setRecordsOutput(true);
        Tool talker;
        // Unique, so earlier runs' output in the journal can't make this pass.
        talker.id = QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
        talker.name = u"Talker"_s;
        talker.command = u"sh"_s;
        talker.arguments = u"-c \"echo out; echo err >&2; sleep 1\""_s;

        QVERIFY(runner().start(u"G"_s, talker));
        QVERIFY(runner().isRunning(u"G"_s, talker.id)); // the tool itself, not a wrapper
        QTRY_VERIFY_WITH_TIMEOUT(!runner().isRunning(u"G"_s, talker.id), 6000);
        QTRY_VERIFY_WITH_TIMEOUT(ToolRunner::recordedOutput(talker.id).value_or(QString())
                                     .contains(u"err"_s),
                                 5000);
        QVERIFY(ToolRunner::recordedOutput(talker.id)->contains(u"out"_s));
        QCOMPARE(QDir(m_dir->path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot),
                 QStringList{u"running.json"_s}); // still nothing kept by Familiar
    }

};

QTEST_GUILESS_MAIN(TestToolRunner)
#include "tst_toolrunner.moc"
