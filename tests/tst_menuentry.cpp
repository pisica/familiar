// The applications-menu entry, written into a temporary XDG_DATA_HOME. Where
// `gio` is available, entries are really launched, as the desktop would.
#include "platform/MenuEntry.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
namespace platform = familiar::platform;

namespace {

QImage icon()
{
    QImage image(64, 64, QImage::Format_ARGB32);
    image.fill(Qt::darkCyan);
    return image;
}

QString entryFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation)
        + u"/familiar.desktop"_s;
}

} // namespace

class TestMenuEntry : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_home;
    QString m_marker;

    // A program that leaves a mark saying which one it is when started. The
    // folder's name has characters that need quoting in a menu entry.
    QString makeProgram(const QString &name)
    {
        const QString folder = m_home.filePath(u"My Games $HOME `x` 100%"_s);
        QDir().mkpath(folder);
        const QString path = folder + u'/' + name;
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly))
            return {};
        file.write("#!/bin/sh\necho " + name.toUtf8() + " > '" + m_marker.toUtf8() + "'\n");
        file.close();
        file.setPermissions(file.permissions() | QFileDevice::ExeOwner);
        return path;
    }

    // Starts the entry the way the desktop does; returns which program ran,
    // or an empty string if launching can't be checked here.
    QString launchEntry()
    {
        if (QStandardPaths::findExecutable(u"gio"_s).isEmpty())
            return {};
        QFile::remove(m_marker);
        QProcess gio;
        gio.start(u"gio"_s, {u"launch"_s, entryFile()});
        if (!gio.waitForFinished(5000) || gio.exitCode() != 0)
            return u"gio failed: "_s + QString::fromUtf8(gio.readAllStandardError());
        QFile marker(m_marker);
        for (int i = 0; i < 50 && !marker.exists(); ++i)
            QTest::qWait(100);
        return marker.open(QIODevice::ReadOnly) ? QString::fromUtf8(marker.readAll()).trimmed()
                                                : u"nothing ran"_s;
    }

private slots:
    void initTestCase()
    {
        if (!platform::canAddMenuEntry())
            QSKIP("Menu entries aren't offered on this system.");
        QVERIFY(m_home.isValid());
        qputenv("XDG_DATA_HOME", m_home.filePath(u"share"_s).toUtf8());
        m_marker = m_home.filePath(u"ran"_s);
    }

    void cleanup() { QVERIFY(platform::removeMenuEntry()); }

    // Familiar never adds itself to the menu unless asked.
    void noEntryUnlessAsked()
    {
        QVERIFY(!platform::hasMenuEntry());
        QCOMPARE(platform::followMovedProgram(makeProgram(u"a"_s), icon()), false);
        QVERIFY(!platform::hasMenuEntry());
    }

    void entryStartsTheProgram()
    {
        const QString program = makeProgram(u"a"_s);
        QVERIFY(platform::addMenuEntry(program, icon()));
        QVERIFY(platform::hasMenuEntry());
        if (!QStandardPaths::findExecutable(u"desktop-file-validate"_s).isEmpty()) {
            QProcess validate;
            validate.start(u"desktop-file-validate"_s, {entryFile()});
            QVERIFY(validate.waitForFinished(5000));
            QVERIFY2(validate.exitCode() == 0, validate.readAllStandardOutput().constData());
        }
        const QString ran = launchEntry();
        if (ran.isEmpty())
            QSKIP("No gio here to launch the entry with.");
        QCOMPARE(ran, u"a"_s);
    }

    void removingLeavesOtherEntriesAlone()
    {
        const QString other = QFileInfo(entryFile()).absolutePath() + u"/some-game.desktop"_s;
        QVERIFY(platform::addMenuEntry(makeProgram(u"a"_s), icon()));
        QFile file(other);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();

        QVERIFY(platform::removeMenuEntry());
        QVERIFY(!platform::hasMenuEntry());
        QVERIFY(QFileInfo::exists(other));
        QFile::remove(other);
    }

    // The AppImage was moved or renamed: the entry follows it, the next time
    // it's started from its new place.
    void followsAMovedProgram()
    {
        const QString before = makeProgram(u"a"_s);
        QVERIFY(platform::addMenuEntry(before, icon()));
        const QString after = QFileInfo(before).absolutePath() + u"/b"_s;
        QVERIFY(QFile::rename(before, after));
        // The renamed script still says "a"; make it say which one it is now.
        QFile::remove(after);
        QCOMPARE(makeProgram(u"b"_s), after);

        QCOMPARE(platform::followMovedProgram(after, icon()), true);
        const QString ran = launchEntry();
        if (!ran.isEmpty())
            QCOMPARE(ran, u"b"_s);
    }

    // Another copy that still exists keeps its entry: e.g. the dev build
    // running while the entry is for the installed AppImage.
    void entryForAnotherExistingCopyIsKept()
    {
        QVERIFY(platform::addMenuEntry(makeProgram(u"a"_s), icon()));
        QCOMPARE(platform::followMovedProgram(makeProgram(u"b"_s), icon()), false);
        const QString ran = launchEntry();
        if (!ran.isEmpty())
            QCOMPARE(ran, u"a"_s);
    }
};

QTEST_GUILESS_MAIN(TestMenuEntry)
#include "tst_menuentry.moc"
