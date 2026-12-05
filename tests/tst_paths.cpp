// Where Familiar keeps things, with the standard folders redirected into a
// temporary one.
#include "app/Paths.h"
#include "app/Settings.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace Qt::StringLiterals;
using familiar::HotkeyAction;
using familiar::Paths;
using familiar::Settings;

namespace {

void write(const QString &path, const QByteArray &content)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(content);
}

} // namespace

class TestPaths : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_home;

    [[nodiscard]] QString home(const QString &path) const { return m_home->filePath(path); }

private slots:
    void init()
    {
        m_home = std::make_unique<QTemporaryDir>();
        QVERIFY(m_home->isValid());
        qputenv("XDG_CONFIG_HOME", home(u".config"_s).toUtf8());
        qputenv("XDG_DATA_HOME", home(u".local/share"_s).toUtf8());
        qputenv("XDG_STATE_HOME", home(u".local/state"_s).toUtf8());
    }

    void standardFolders()
    {
        const Paths paths = familiar::resolvePaths({});
        QCOMPARE(paths.settingsFile(), home(u".config/familiar/settings.ini"_s));
        QCOMPARE(paths.dataDir, home(u".local/share/familiar"_s));
        QCOMPARE(paths.stateDir, home(u".local/state/familiar"_s));
        QCOMPARE(paths.logDir, home(u".local/state/familiar"_s));
        QVERIFY(!paths.dataDirFixed);
    }

    // Earlier versions kept settings.ini and running.json with the notes:
    // they move to their own folders, keeping what was in them; notes stay.
    void bringsOverWhatEarlierVersionsKeptWithTheNotes()
    {
        {
            Settings old(home(u".local/share/familiar/settings.ini"_s));
            old.setHotkey(HotkeyAction::QuickNote, QKeySequence(u"Ctrl+Shift+Q"_s));
        }
        write(home(u".local/share/familiar/running.json"_s), "{}\n");
        write(home(u".local/share/familiar/contexts/Game/_now.md"_s), "- [ ] keep me\n");

        const Paths paths = familiar::resolvePaths({});
        QCOMPARE(Settings(paths.settingsFile()).hotkey(HotkeyAction::QuickNote),
                 QKeySequence(u"Ctrl+Shift+Q"_s));
        QVERIFY(QFileInfo::exists(paths.stateDir + u"/running.json"_s));
        QVERIFY(!QFileInfo::exists(paths.dataDir + u"/settings.ini"_s));
        QVERIFY(!QFileInfo::exists(paths.dataDir + u"/running.json"_s));
        QVERIFY(QFileInfo::exists(paths.dataDir + u"/contexts/Game/_now.md"_s));
    }

    // If both exist, the one in the new place wins and the old one is left alone.
    void neverOverwritesNewerSettings()
    {
        Settings(home(u".local/share/familiar/settings.ini"_s))
            .setHotkey(HotkeyAction::QuickNote, QKeySequence(u"Ctrl+Shift+Q"_s));
        Settings(home(u".config/familiar/settings.ini"_s))
            .setHotkey(HotkeyAction::QuickNote, QKeySequence(u"Ctrl+Shift+W"_s));

        const Paths paths = familiar::resolvePaths({});
        QCOMPARE(Settings(paths.settingsFile()).hotkey(HotkeyAction::QuickNote),
                 QKeySequence(u"Ctrl+Shift+W"_s));
        QVERIFY(QFileInfo::exists(home(u".local/share/familiar/settings.ini"_s)));
    }

    void movedNotesAreFoundAgain()
    {
        Settings(home(u".config/familiar/settings.ini"_s)).setDataFolder(home(u"Sync/notes"_s));
        QCOMPARE(familiar::resolvePaths({}).dataDir, home(u"Sync/notes"_s));
    }

    // --data and the like keep everything inside that folder, and never touch
    // the standard ones.
    void givenDataFolderKeepsEverythingInside()
    {
        Settings(home(u".config/familiar/settings.ini"_s)).setDataFolder(home(u"Sync/notes"_s));
        write(home(u".local/share/familiar/settings.ini"_s), "");

        const QString given = home(u"devdata"_s);
        const Paths paths = familiar::resolvePaths(given);
        QCOMPARE(paths.dataDir, given);
        QCOMPARE(paths.settingsFile(), given + u"/settings.ini"_s);
        QCOMPARE(paths.stateDir, given);
        QCOMPARE(paths.logDir, given + u"/logs"_s);
        QVERIFY(paths.dataDirFixed);
        QVERIFY(QFileInfo::exists(home(u".local/share/familiar/settings.ini"_s)));
    }
};

QTEST_GUILESS_MAIN(TestPaths)
#include "tst_paths.moc"
