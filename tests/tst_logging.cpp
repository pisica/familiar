#include "app/LogFile.h"
#include "app/Logging.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using familiar::LogFile;

namespace {

QString readAll(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

} // namespace

class TestLogging : public QObject {
    Q_OBJECT

private slots:
    void linesReachTheFileAtOnce()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"logs/familiar.log"_s); // folder doesn't exist yet
        LogFile log(path);
        QVERIFY(log.open());
        log.writeLine(u"first"_s);
        log.writeLine(u"second"_s);
        // Readable while the log is still open: nothing waits in a buffer.
        QCOMPARE(readAll(path), u"first\nsecond\n"_s);
    }

    void keepsAddingToAnExistingLog()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"familiar.log"_s);
        {
            LogFile log(path);
            QVERIFY(log.open());
            log.writeLine(u"yesterday"_s);
        }
        LogFile log(path);
        QVERIFY(log.open());
        log.writeLine(u"today"_s);
        QCOMPARE(readAll(path), u"yesterday\ntoday\n"_s);
    }

    void neverMoreThanTwoFilesOfAboutTheCap()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"familiar.log"_s);
        constexpr qint64 cap = 100;
        LogFile log(path, cap);
        QVERIFY(log.open());
        for (int i = 0; i < 50; ++i)
            log.writeLine(u"line %1 of the log"_s.arg(i));

        QCOMPARE(QDir(dir.path()).entryList(QDir::Files),
                 (QStringList{u"familiar.log"_s, u"familiar.log.1"_s}));
        QVERIFY(QFileInfo(path).size() <= cap);
        QVERIFY(QFileInfo(path + u".1"_s).size() <= cap);
        // The newest line is in the current file, the ones just before it in the previous one.
        QVERIFY(readAll(path).endsWith(u"line 49 of the log\n"_s));
        QVERIFY(!readAll(path + u".1"_s).isEmpty());
    }

    void unwritableFolderFailsWithoutStoppingAnything()
    {
        QTemporaryDir dir;
        QFile::setPermissions(dir.path(), QFileDevice::ReadOwner | QFileDevice::ExeOwner);
        LogFile log(dir.filePath(u"familiar.log"_s));
        QVERIFY(!log.open());
        log.writeLine(u"goes nowhere"_s); // must not crash
        QFile::setPermissions(dir.path(), QFileDevice::ReadOwner | QFileDevice::WriteOwner
                                              | QFileDevice::ExeOwner);
    }

    // Everything logged, Familiar's categories and Qt's own messages, ends up
    // in the file, with its level and category.
    void allMessagesGoToTheLogFile()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"familiar.log"_s);
        QVERIFY(familiar::logToFile(path));
        qCWarning(lcTools) << "Cannot save running tools";
        qCInfo(lcApp) << "Switched to game";
        qWarning("a message from Qt itself");
        qCDebug(lcApp) << "debug is off by default";

        const QString log = readAll(path);
        QVERIFY(log.contains(u"familiar.tools"_s));
        QVERIFY(log.contains(u"Cannot save running tools"_s));
        QVERIFY(log.contains(u"Switched to game"_s));
        QVERIFY(log.contains(u"a message from Qt itself"_s));
        QVERIFY(!log.contains(u"debug is off by default"_s));
        QCOMPARE(log.count(u'\n'), 3); // one line per message
    }
};

QTEST_GUILESS_MAIN(TestLogging)
#include "tst_logging.moc"
