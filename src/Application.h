#pragma once

#include "app/Command.h"
#include "app/ContextWatcher.h"
#include "app/HotkeyManager.h"
#include "app/InstanceChannel.h"
#include "app/Paths.h"
#include "app/Settings.h"
#include "app/ToolRunner.h"
#include "core/NoteStore.h"
#include "core/ToolStore.h"

#include <QObject>
#include <qwindowdefs.h> // WId

#include <memory>

class QSystemTrayIcon;

namespace familiar {

namespace ui {
class AppMenu;
class MainWindow;
class Overlay;
class QuickNoteBar;
} // namespace ui

// The running Familiar instance. Owns the stores and services, the overlay,
// quick-note bar, tray icon and main window, and connects them. It holds the
// one piece of shared state: which game context is selected.
class Application final : public QObject {
    Q_OBJECT

public:
    explicit Application(const Paths &paths, QObject *parent = nullptr);
    ~Application() override;

    Application(const Application &) = delete;
    Application &operator=(const Application &) = delete;

    // Listens for requests from later `familiar` invocations.
    [[nodiscard]] Result<> listenForRequests();
    void execute(const Request &request);

private:
    void selectContext(const QString &context);
    void adoptRenamedContext(const QString &newName);
    void refreshFromDisk();
    void setOverlayVisible(bool visible);
    void placeOverlay();

    void showQuickNoteBar();
    void submitQuickNote(const QString &text);
    void returnFocusToGame();

    void showMainWindow();
    void showSettings();
    void followMovedProgram();
    // Asks where to keep the notes and moves them there; true if Familiar
    // should now restart to use the new place.
    [[nodiscard]] bool moveDataFolder(QWidget *parent);
    // Starts a new Familiar and quits this one, leaving tools running.
    void restart();
    // Quit from the menu: confirms which tools close along with Familiar.
    void quitInteractively();
    void showDebugDialogs();
    void createContextInteractively();

    void startToolsForContext();
    void onAboutToQuit();
    // Shows an error on the overlay and logs it.
    void showError(const QString &message);

    Paths m_paths;
    Settings m_settings;
    NoteStore m_notes;
    ToolStore m_tools;
    ToolRunner m_runner;
    ContextWatcher m_watcher;
    HotkeyManager m_hotkeys;
    InstanceServer m_server;

    // Declaration order matters: the tray icon refers to the menu, so it is
    // declared after it and destroyed before it.
    std::unique_ptr<ui::Overlay> m_overlay;
    std::unique_ptr<ui::QuickNoteBar> m_quickNoteBar;
    std::unique_ptr<ui::AppMenu> m_menu;
    std::unique_ptr<QSystemTrayIcon> m_tray;
    std::unique_ptr<ui::MainWindow> m_mainWindow;

    QString m_context;
    WId m_focusBeforeQuickNote = 0;     // the game, to hand focus back to
    bool m_toolsStoppedForQuit = false; // quitInteractively() already handled them
    bool m_restarting = false;
};

} // namespace familiar
