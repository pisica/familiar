#include "app/Settings.h"

#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using familiar::HotkeyAction;
using familiar::Settings;

class TestSettings : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    QString file() const { return m_dir.filePath(u"settings.ini"_s); }

private slots:
    void defaults()
    {
        const Settings settings(m_dir.filePath(u"fresh.ini"_s));
        for (const HotkeyAction action : familiar::kHotkeyActions) {
            QCOMPARE(settings.hotkey(action), Settings::defaultHotkey(action));
            QVERIFY(!Settings::defaultHotkey(action).isEmpty());
            QVERIFY(!Settings::displayName(action).isEmpty());
        }
        QVERIFY(settings.overlayVisible());
        QVERIFY(!settings.overlayPosition());
        QVERIFY(!settings.overlaySize());
        QVERIFY(settings.currentContext().isEmpty());
        QVERIFY(settings.overlayOpacity() > 0.0 && settings.overlayOpacity() <= 1.0);
    }

    void persistsAcrossInstances()
    {
        {
            Settings settings(file());
            settings.setHotkey(HotkeyAction::QuickNote, QKeySequence(u"Ctrl+Shift+F9"_s));
            settings.setOverlayVisible(false);
            settings.setOverlayPosition({12, 34});
            settings.setOverlaySize({400, 300});
            settings.setCurrentContext(u"Dragon Age Inquisition"_s);
            settings.setOverlayOpacity(0.5);
        }
        const Settings settings(file());
        QCOMPARE(settings.hotkey(HotkeyAction::QuickNote), QKeySequence(u"Ctrl+Shift+F9"_s));
        QVERIFY(!settings.overlayVisible());
        QCOMPARE(settings.overlayPosition(), QPoint(12, 34));
        QCOMPARE(settings.overlaySize(), QSize(400, 300));
        QCOMPARE(settings.currentContext(), u"Dragon Age Inquisition"_s);
        QCOMPARE(settings.overlayOpacity(), 0.5);
    }

    void emptyHotkeyMeansTurnedOff()
    {
        Settings settings(m_dir.filePath(u"off.ini"_s));
        settings.setHotkey(HotkeyAction::MainWindow, QKeySequence());
        QVERIFY(settings.hotkey(HotkeyAction::MainWindow).isEmpty());
    }

    void opacityIsClamped()
    {
        Settings settings(m_dir.filePath(u"clamp.ini"_s));
        settings.setOverlayOpacity(5.0);
        QCOMPARE(settings.overlayOpacity(), Settings::kMaxOverlayOpacity);
        settings.setOverlayOpacity(-1.0);
        QCOMPARE(settings.overlayOpacity(), Settings::kMinOverlayOpacity);
    }
};

QTEST_GUILESS_MAIN(TestSettings)
#include "tst_settings.moc"
