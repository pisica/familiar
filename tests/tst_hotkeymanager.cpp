// Runs on the offscreen platform, where global hotkeys can't be grabbed: that
// makes every grab fail, which is exactly the path that must not lose settings.
#include "app/HotkeyManager.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using familiar::HotkeyAction;
using familiar::HotkeyManager;
using familiar::Settings;

class TestHotkeyManager : public QObject {
    Q_OBJECT

private slots:
    void failedGrabsAreReportedPerHotkey()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(u"settings.ini"_s));
        HotkeyManager hotkeys(settings);

        const QStringList problems = hotkeys.applySaved();
        QCOMPARE(problems.size(), qsizetype(familiar::kHotkeyActions.size()));
        QVERIFY(problems.first().startsWith(Settings::displayName(HotkeyAction::QuickNote)));
        QVERIFY(hotkeys.shortcutText(HotkeyAction::QuickNote).isEmpty());
    }

    void failedSaveKeepsThePreviousHotkeys()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(u"settings.ini"_s));
        HotkeyManager hotkeys(settings);
        const HotkeyManager::Hotkeys before = hotkeys.saved();

        HotkeyManager::Hotkeys changed = before;
        changed[HotkeyAction::QuickNote] = QKeySequence(u"Ctrl+Shift+F9"_s);
        QSignalSpy activeChanged(&hotkeys, &HotkeyManager::activeHotkeysChanged);
        QVERIFY(!hotkeys.trySave(changed).isEmpty());

        QCOMPARE(hotkeys.saved(), before); // nothing saved
        QVERIFY(activeChanged.count() >= 1);
        QVERIFY(hotkeys.shortcutText(HotkeyAction::QuickNote).isEmpty()); // nothing grabbed
    }

    void turnedOffHotkeysAreNotProblems()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(u"settings.ini"_s));
        HotkeyManager hotkeys(settings);
        HotkeyManager::Hotkeys allOff;
        for (const HotkeyAction action : familiar::kHotkeyActions)
            allOff[action] = QKeySequence();

        QVERIFY(hotkeys.trySave(allOff).isEmpty());
        for (const HotkeyAction action : familiar::kHotkeyActions)
            QVERIFY(settings.hotkey(action).isEmpty());
    }
};

QTEST_MAIN(TestHotkeyManager)
#include "tst_hotkeymanager.moc"
