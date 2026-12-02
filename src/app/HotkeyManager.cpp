#include "app/HotkeyManager.h"

namespace familiar {

HotkeyManager::HotkeyManager(Settings &settings, QObject *parent)
    : QObject(parent),
      m_settings(settings)
{
    connect(&m_hotkeys, &platform::GlobalHotkeys::activated, this,
            [this](int id) { emit triggered(static_cast<HotkeyAction>(id)); });
}

QStringList HotkeyManager::applySaved()
{
    return grab(saved());
}

QStringList HotkeyManager::trySave(const Hotkeys &hotkeys)
{
    QStringList problems = grab(hotkeys);
    if (!problems.isEmpty()) {
        suspend();
        return problems;
    }
    for (const auto &[action, sequence] : hotkeys)
        m_settings.setHotkey(action, sequence);
    return {};
}

void HotkeyManager::suspend()
{
    m_hotkeys.unregisterAll();
    m_active.clear();
    emit activeHotkeysChanged();
}

HotkeyManager::Hotkeys HotkeyManager::saved() const
{
    Hotkeys hotkeys;
    for (const HotkeyAction action : kHotkeyActions)
        hotkeys[action] = m_settings.hotkey(action);
    return hotkeys;
}

QString HotkeyManager::shortcutText(HotkeyAction action) const
{
    const auto it = m_active.find(action);
    return it != m_active.end() ? it->second.toString(QKeySequence::NativeText) : QString();
}

QStringList HotkeyManager::grab(const Hotkeys &hotkeys)
{
    m_hotkeys.unregisterAll();
    m_active.clear();
    QStringList problems;
    for (const auto &[action, sequence] : hotkeys) {
        if (sequence.isEmpty())
            continue; // turned off
        if (auto ok = m_hotkeys.registerHotkey(int(action), sequence); !ok) {
            problems << tr("%1: %2").arg(Settings::displayName(action), ok.error());
            continue;
        }
        m_active[action] = sequence;
    }
    emit activeHotkeysChanged();
    return problems;
}

} // namespace familiar
