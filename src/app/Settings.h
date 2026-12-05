#pragma once

#include <QByteArray>
#include <QCoreApplication>
#include <QKeySequence>
#include <QPoint>
#include <QSettings>
#include <QSize>

#include <array>
#include <optional>

namespace familiar {

enum class HotkeyAction {
    QuickNote,
    ToggleOverlay,
    MainWindow,
};

inline constexpr std::array kHotkeyActions{
    HotkeyAction::QuickNote,
    HotkeyAction::ToggleOverlay,
    HotkeyAction::MainWindow,
};

// Typed access to settings.ini (see Paths). Every key and default lives here.
class Settings {
    Q_DECLARE_TR_FUNCTIONS(familiar::Settings)

public:
    explicit Settings(const QString &file);

    Settings(const Settings &) = delete;
    Settings &operator=(const Settings &) = delete;

    [[nodiscard]] static QKeySequence defaultHotkey(HotkeyAction action);
    [[nodiscard]] static QString displayName(HotkeyAction action);

    // An empty sequence means the hotkey is turned off.
    [[nodiscard]] QKeySequence hotkey(HotkeyAction action) const;
    void setHotkey(HotkeyAction action, const QKeySequence &sequence);

    [[nodiscard]] double overlayOpacity() const;
    void setOverlayOpacity(double opacity);
    static constexpr double kMinOverlayOpacity = 0.2;
    static constexpr double kMaxOverlayOpacity = 1.0;

    [[nodiscard]] bool overlayVisible() const;
    void setOverlayVisible(bool visible);

    [[nodiscard]] std::optional<QPoint> overlayPosition() const;
    void setOverlayPosition(const QPoint &topLeft);

    // The size the overlay was resized to; none until it has been.
    [[nodiscard]] std::optional<QSize> overlaySize() const;
    void setOverlaySize(const QSize &size);

    [[nodiscard]] QString currentContext() const;
    void setCurrentContext(const QString &context);

    // Where the notes are kept, if the user moved them; empty for the standard
    // folder. Written to disk at once: Familiar restarts right after changing it.
    [[nodiscard]] QString dataFolder() const;
    void setDataFolder(const QString &folder);

    [[nodiscard]] QByteArray mainWindowGeometry() const;
    void setMainWindowGeometry(const QByteArray &geometry);
    [[nodiscard]] QByteArray mainWindowSplitterState() const;
    void setMainWindowSplitterState(const QByteArray &state);

private:
    QSettings m_settings;
};

} // namespace familiar
