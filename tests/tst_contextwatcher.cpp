#include "app/ContextWatcher.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using familiar::ContextWatcher;

namespace {

void append(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Append));
    file.write(bytes);
}

} // namespace

class TestContextWatcher : public QObject {
    Q_OBJECT

private slots:
    // An editor that writes a page in place (no rename, no new file) must be noticed.
    void noticesPagesEditedInPlace()
    {
        QTemporaryDir dir;
        append(dir.filePath(u"dorian.md"_s), "# Dorian\n");
        ContextWatcher watcher;
        watcher.watch(dir.path(), {u"*.md"_s});
        QSignalSpy changed(&watcher, &ContextWatcher::changed);

        append(dir.filePath(u"dorian.md"_s), "- Knight Enchanter\n");
        QTRY_COMPARE_WITH_TIMEOUT(changed.count(), 1, 2000);
    }

    void noticesNewPagesAndWatchesThem()
    {
        QTemporaryDir dir;
        ContextWatcher watcher;
        watcher.watch(dir.path(), {u"*.md"_s});
        QSignalSpy changed(&watcher, &ContextWatcher::changed);

        append(dir.filePath(u"new.md"_s), "# New\n");
        QTRY_COMPARE_WITH_TIMEOUT(changed.count(), 1, 2000);
        append(dir.filePath(u"new.md"_s), "- more\n"); // now watched as a file
        QTRY_COMPARE_WITH_TIMEOUT(changed.count(), 2, 2000);
    }

    void burstsAreCoalesced()
    {
        QTemporaryDir dir;
        append(dir.filePath(u"a.md"_s), "x\n");
        ContextWatcher watcher;
        watcher.watch(dir.path(), {u"*.md"_s});
        QSignalSpy changed(&watcher, &ContextWatcher::changed);

        for (int i = 0; i < 5; ++i)
            append(dir.filePath(u"a.md"_s), "more\n");
        QTRY_COMPARE_WITH_TIMEOUT(changed.count(), 1, 2000);
        QTest::qWait(300);
        QCOMPARE(changed.count(), 1);
    }

    void ignoresOtherFilesAndStops()
    {
        QTemporaryDir dir;
        append(dir.filePath(u"notes.txt"_s), "x\n");
        ContextWatcher watcher;
        watcher.watch(dir.path(), {u"*.md"_s});
        QSignalSpy changed(&watcher, &ContextWatcher::changed);
        append(dir.filePath(u"notes.txt"_s), "edited in place\n");
        QTest::qWait(400);
        QCOMPARE(changed.count(), 0);

        watcher.watch(QString(), {});
        append(dir.filePath(u"after.md"_s), "x\n");
        QTest::qWait(400);
        QCOMPARE(changed.count(), 0);
    }
};

QTEST_GUILESS_MAIN(TestContextWatcher)
#include "tst_contextwatcher.moc"
