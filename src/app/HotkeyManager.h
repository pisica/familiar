#pragma once

#include "app/Settings.h"
#include "platform/GlobalHotkeys.h"

#include <QKeySequence>
#include <QObject>
#include <QStringList>

#include <map>

namespace familiar {

// The configured global hotkeys: grabs them, reports when one is pressed, and
// changes them without ever leaving the user with half-applied settings.
class HotkeyManager final : public QObject {
    Q_OBJECT

public:
    using Hotkeys = std::map<HotkeyAction, QKeySequence>;

    explicit HotkeyManager(Settings &settings, QObject *parent = nullptr);

    // Grabs the hotkeys saved in the settings. Returns one message per hotkey
    // that couldn't be grabbed (the others still work).
    QStringList applySaved();

    // Grabs `hotkeys` and, if all of them work, saves them. Otherwise nothing is
    // saved, nothing stays grabbed, and the problems are returned: call
    // applySaved() to go back to the saved hotkeys.
    QStringList trySave(const Hotkeys &hotkeys);

    // Releases every grab, e.g. while the user records new key combinations.
    void suspend();

    [[nodiscard]] Hotkeys saved() const;
    // The active key combination as shown to the user; empty if off or unavailable.
    [[nodiscard]] QString shortcutText(HotkeyAction action) const;

signals:
    void triggered(familiar::HotkeyAction action);
    void activeHotkeysChanged();

private:
    QStringList grab(const Hotkeys &hotkeys);

    Settings &m_settings;
    platform::GlobalHotkeys m_hotkeys;
    Hotkeys m_active;
};

} // namespace familiar
