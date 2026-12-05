#include "app/Settings.h"

#include <QtGlobal>

using namespace Qt::StringLiterals;

namespace familiar {
namespace {

// Keys in settings.ini.
namespace key {
constexpr auto kOverlayOpacity = "overlay/opacity";
constexpr auto kOverlayVisible = "overlay/visible";
constexpr auto kOverlayPosition = "overlay/position";
constexpr auto kOverlaySize = "overlay/size";
constexpr auto kCurrentContext = "context/current";
constexpr auto kMainGeometry = "mainWindow/geometry";
constexpr auto kMainSplitter = "mainWindow/splitter";
constexpr auto kDataFolder = "data/folder";

const char *hotkey(HotkeyAction action)
{
    switch (action) {
    case HotkeyAction::QuickNote:
        return "hotkeys/quickNote";
    case HotkeyAction::ToggleOverlay:
        return "hotkeys/toggleOverlay";
    case HotkeyAction::MainWindow:
        return "hotkeys/mainWindow";
    }
    Q_UNREACHABLE_RETURN("");
}
} // namespace key

constexpr double kDefaultOverlayOpacity = 0.82;

} // namespace

Settings::Settings(const QString &file) : m_settings(file, QSettings::IniFormat) { }

QKeySequence Settings::defaultHotkey(HotkeyAction action)
{
    switch (action) {
    case HotkeyAction::QuickNote:
        return QKeySequence(u"Ctrl+Alt+N"_s);
    case HotkeyAction::ToggleOverlay:
        return QKeySequence(u"Ctrl+Alt+O"_s);
    case HotkeyAction::MainWindow:
        return QKeySequence(u"Ctrl+Alt+M"_s);
    }
    Q_UNREACHABLE_RETURN(QKeySequence());
}

QString Settings::displayName(HotkeyAction action)
{
    switch (action) {
    case HotkeyAction::QuickNote:
        return tr("Quick note");
    case HotkeyAction::ToggleOverlay:
        return tr("Show/hide overlay");
    case HotkeyAction::MainWindow:
        return tr("Main window");
    }
    Q_UNREACHABLE_RETURN(QString());
}

QKeySequence Settings::hotkey(HotkeyAction action) const
{
    const char *k = key::hotkey(action);
    if (!m_settings.contains(k))
        return defaultHotkey(action);
    return QKeySequence::fromString(m_settings.value(k).toString(), QKeySequence::PortableText);
}

void Settings::setHotkey(HotkeyAction action, const QKeySequence &sequence)
{
    m_settings.setValue(key::hotkey(action), sequence.toString(QKeySequence::PortableText));
}

double Settings::overlayOpacity() const
{
    const double value = m_settings.value(key::kOverlayOpacity, kDefaultOverlayOpacity).toDouble();
    return qBound(kMinOverlayOpacity, value, kMaxOverlayOpacity);
}

void Settings::setOverlayOpacity(double opacity)
{
    m_settings.setValue(key::kOverlayOpacity,
                        qBound(kMinOverlayOpacity, opacity, kMaxOverlayOpacity));
}

bool Settings::overlayVisible() const
{
    return m_settings.value(key::kOverlayVisible, true).toBool();
}

void Settings::setOverlayVisible(bool visible)
{
    m_settings.setValue(key::kOverlayVisible, visible);
}

std::optional<QPoint> Settings::overlayPosition() const
{
    const QVariant value = m_settings.value(key::kOverlayPosition);
    if (!value.isValid())
        return std::nullopt;
    return value.toPoint();
}

void Settings::setOverlayPosition(const QPoint &topLeft)
{
    m_settings.setValue(key::kOverlayPosition, topLeft);
}

std::optional<QSize> Settings::overlaySize() const
{
    const QSize size = m_settings.value(key::kOverlaySize).toSize();
    if (!size.isValid() || size.isEmpty())
        return std::nullopt;
    return size;
}

void Settings::setOverlaySize(const QSize &size)
{
    m_settings.setValue(key::kOverlaySize, size);
}

QString Settings::currentContext() const
{
    return m_settings.value(key::kCurrentContext).toString();
}

void Settings::setCurrentContext(const QString &context)
{
    m_settings.setValue(key::kCurrentContext, context);
}

QString Settings::dataFolder() const
{
    return m_settings.value(key::kDataFolder).toString();
}

void Settings::setDataFolder(const QString &folder)
{
    if (folder.isEmpty())
        m_settings.remove(key::kDataFolder);
    else
        m_settings.setValue(key::kDataFolder, folder);
    m_settings.sync();
}

QByteArray Settings::mainWindowGeometry() const
{
    return m_settings.value(key::kMainGeometry).toByteArray();
}

void Settings::setMainWindowGeometry(const QByteArray &geometry)
{
    m_settings.setValue(key::kMainGeometry, geometry);
}

QByteArray Settings::mainWindowSplitterState() const
{
    return m_settings.value(key::kMainSplitter).toByteArray();
}

void Settings::setMainWindowSplitterState(const QByteArray &state)
{
    m_settings.setValue(key::kMainSplitter, state);
}

} // namespace familiar
