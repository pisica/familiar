#include "Application.h"

#include "app/DataFolder.h"
#include "app/Logging.h"
#include "app/ToolLauncher.h"
#include "platform/MenuEntry.h"
#include "platform/WindowFocus.h"
#include "ui/AppIcon.h"
#include "ui/AppMenu.h"
#include "ui/ContextDialogs.h"
#include "ui/DebugCapture.h"
#include "ui/ErrorMessage.h"
#include "ui/MainWindow.h"
#include "ui/Overlay.h"
#include "ui/QuickNoteBar.h"
#include "ui/QuitDialog.h"
#include "ui/SettingsDialog.h"

#include <QApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QScreen>
#include <QSystemTrayIcon>
#include <QTimer>

#include <algorithm>
#include <chrono>
#include <iterator>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace familiar {
namespace {

constexpr int kOverlayScreenMargin = 24;
constexpr auto kErrorMessageDuration = 6s;
constexpr auto kHintMessageDuration = 4s;
// How long tools get to close cleanly when Familiar quits, before they are killed.
constexpr auto kQuitGracePeriod = 3s;
// The window manager may not have mapped the quick-note bar yet when the first
// activation request arrives; one retry after this delay covers that.
constexpr auto kActivationRetryDelay = 80ms;

Command commandFor(HotkeyAction action)
{
    switch (action) {
    case HotkeyAction::QuickNote:
        return Command::QuickNote;
    case HotkeyAction::ToggleOverlay:
        return Command::ToggleOverlay;
    case HotkeyAction::MainWindow:
        return Command::MainWindow;
    }
    Q_UNREACHABLE_RETURN(Command::ShowOverlay);
}

QString addedNoteMessage(const AddedNote &added)
{
    if (added.wentToCurrentState())
        return Application::tr("✓ Added to current state");
    QStringList pages;
    for (const QString &page : added.pages) {
        pages << (added.createdPages.contains(page) ? Application::tr("#%1 (new)").arg(page)
                                                    : u"#"_s + page);
    }
    return Application::tr("✓ Added to %1").arg(pages.join(u", "_s));
}

} // namespace

Application::Application(const Paths &paths, QObject *parent)
    : QObject(parent),
      m_paths(paths),
      m_settings(paths.settingsFile()),
      m_notes(paths.dataDir),
      m_tools(m_notes),
      m_runner(paths.stateDir),
      m_hotkeys(m_settings),
      m_server(paths.configDir),
      m_overlay(std::make_unique<ui::Overlay>()),
      m_quickNoteBar(std::make_unique<ui::QuickNoteBar>())
{
    QDir().mkpath(m_notes.contextsDir());
    followMovedProgram();

    m_menu = std::make_unique<ui::AppMenu>(m_notes, m_runner, [this] {
        return ui::AppMenu::State{
            .context = m_context,
            .overlayVisible = m_overlay->isVisible(),
        };
    });
    connect(m_menu.get(), &ui::AppMenu::overlayVisibilityRequested, this,
            &Application::setOverlayVisible);
    connect(m_menu.get(), &ui::AppMenu::contextRequested, this, &Application::selectContext);
    connect(m_menu.get(), &ui::AppMenu::newContextRequested, this,
            &Application::createContextInteractively);
    connect(m_menu.get(), &ui::AppMenu::quitRequested, this, &Application::quitInteractively);

    m_overlay->setMenu(m_menu.get());
    m_overlay->setBackgroundOpacity(m_settings.overlayOpacity());
    connect(m_overlay.get(), &ui::Overlay::itemChecked, this,
            [this](const QString &context, const NowItem &item) {
                if (auto ok = m_notes.setItemDone(context, item, true); !ok)
                    showError(ok.error());
                refreshFromDisk();
            });
    connect(m_overlay.get(), &ui::Overlay::quickNoteRequested, this,
            &Application::showQuickNoteBar);
    connect(m_overlay.get(), &ui::Overlay::mainWindowRequested, this, &Application::showMainWindow);
    connect(m_overlay.get(), &ui::Overlay::moved, this,
            [this](const QPoint &topLeft) { m_settings.setOverlayPosition(topLeft); });
    connect(m_overlay.get(), &ui::Overlay::resized, this,
            [this](const QSize &size) { m_settings.setOverlaySize(size); });

    connect(m_quickNoteBar.get(), &ui::QuickNoteBar::submitted, this,
            &Application::submitQuickNote);
    connect(m_quickNoteBar.get(), &ui::QuickNoteBar::cancelled, this,
            &Application::returnFocusToGame);
    connect(m_quickNoteBar.get(), &ui::QuickNoteBar::focusLost, this,
            [this] { m_focusBeforeQuickNote = 0; });

    connect(&m_watcher, &ContextWatcher::changed, this, &Application::refreshFromDisk);
    connect(&m_server, &InstanceServer::requestReceived, this, &Application::execute);
    connect(&m_hotkeys, &HotkeyManager::triggered, this, [this](HotkeyAction action) {
        execute({.command = commandFor(action), .context = {}});
    });
    connect(&m_hotkeys, &HotkeyManager::activeHotkeysChanged, this, [this] {
        m_overlay->setQuickNoteShortcut(m_hotkeys.shortcutText(HotkeyAction::QuickNote));
    });
    connect(qApp, &QCoreApplication::aboutToQuit, this, &Application::onAboutToQuit);

    for (const QString &problem : m_hotkeys.applySaved())
        qCWarning(lcHotkeys).noquote() << problem;

    if (QSystemTrayIcon::isSystemTrayAvailable()) {
        m_tray = std::make_unique<QSystemTrayIcon>(ui::appIcon());
        m_tray->setContextMenu(m_menu.get());
        connect(m_tray.get(), &QSystemTrayIcon::activated, this,
                [this](QSystemTrayIcon::ActivationReason reason) {
                    if (reason == QSystemTrayIcon::Trigger)
                        showMainWindow();
                });
        m_tray->show();
    }

    const QString lastContext = m_settings.currentContext();
    selectContext(m_notes.hasContext(lastContext) ? lastContext : QString());

    placeOverlay();
    setOverlayVisible(m_settings.overlayVisible());
}

Application::~Application() = default;

Result<> Application::listenForRequests()
{
    return m_server.listen();
}

void Application::execute(const Request &request)
{
    if (!request.context.isEmpty()) {
        if (const std::optional<QString> existing = m_notes.findContext(request.context)) {
            selectContext(*existing);
        } else if (const Result<QString> created = m_notes.createContext(request.context)) {
            selectContext(*created);
        } else {
            qCWarning(lcApp).noquote() << created.error();
        }
    }

    switch (request.command) {
    case Command::ShowOverlay:
        setOverlayVisible(true);
        break;
    case Command::HideOverlay:
        setOverlayVisible(false);
        break;
    case Command::ToggleOverlay:
        setOverlayVisible(!m_overlay->isVisible());
        break;
    case Command::QuickNote:
        showQuickNoteBar();
        break;
    case Command::MainWindow:
        showMainWindow();
        break;
    case Command::Quit:
        QCoreApplication::quit();
        break;
    }
}

// --- Game context -------------------------------------------------------------

void Application::selectContext(const QString &context)
{
    const bool changed = context != m_context;
    if (changed)
        qCInfo(lcApp) << "Switched to game" << context;
    m_context = context;
    m_settings.setCurrentContext(context);
    m_overlay->setContextName(context);
    m_quickNoteBar->setContextName(context);
    if (m_tray)
        m_tray->setToolTip(context.isEmpty() ? tr("Familiar") : tr("Familiar — %1").arg(context));
    if (m_mainWindow)
        m_mainWindow->setContext(context);
    m_watcher.watch(context.isEmpty() ? QString() : m_notes.contextDir(context),
                    {u"*.md"_s, QFileInfo(m_tools.toolsFile(context)).fileName()});
    refreshFromDisk();
    if (changed)
        startToolsForContext();
}

void Application::adoptRenamedContext(const QString &newName)
{
    // Same game under a new name: update everything, but it is not a newly
    // selected game, so its "start with this game" tools are left alone.
    m_context = newName;
    selectContext(newName);
}

void Application::refreshFromDisk()
{
    QList<NowItem> openItems;
    QStringList pageTitles;
    if (!m_context.isEmpty()) {
        const QList<NowItem> items = m_notes.currentState(m_context);
        std::copy_if(items.cbegin(), items.cend(), std::back_inserter(openItems),
                     [](const NowItem &item) { return !item.done; });
        for (const PageInfo &page : m_notes.pages(m_context))
            pageTitles << page.title;
    }
    m_overlay->setItems(openItems);
    m_quickNoteBar->setPageTitles(pageTitles);
    if (m_mainWindow && m_mainWindow->isVisible())
        m_mainWindow->reloadFromDisk();
}

void Application::startToolsForContext()
{
    if (m_context.isEmpty())
        return;
    const Result<QList<Tool>> tools = m_tools.load(m_context);
    if (!tools) {
        showError(tools.error());
        return;
    }
    for (const Tool &tool : *tools) {
        if (!tool.startWithContext)
            continue;
        if (auto ok = launchTool(m_runner, m_context, tool); !ok)
            showError(ok.error());
    }
}

void Application::createContextInteractively()
{
    if (const std::optional<QString> created = ui::promptNewContext(nullptr, m_notes))
        selectContext(*created);
}

// --- Overlay ------------------------------------------------------------------

void Application::setOverlayVisible(bool visible)
{
    m_overlay->setVisible(visible);
    if (visible)
        m_overlay->raise();
    m_settings.setOverlayVisible(visible);
}

void Application::placeOverlay()
{
    const std::optional<QPoint> saved = m_settings.overlayPosition();
    const QScreen *screen = saved ? QGuiApplication::screenAt(*saved) : nullptr;
    const QRect available = (screen ? screen : QGuiApplication::primaryScreen())->availableGeometry();
    m_overlay->resize(m_settings.overlaySize()
                          .value_or(ui::Overlay::kDefaultSize)
                          .boundedTo(available.size())
                          .expandedTo(ui::Overlay::kMinimumSize));
    if (screen) {
        m_overlay->move(*saved);
        return;
    }
    m_overlay->move(available.right() - m_overlay->width() - kOverlayScreenMargin,
                    available.top() + kOverlayScreenMargin);
}

// --- Quick notes --------------------------------------------------------------

void Application::showQuickNoteBar()
{
    if (m_context.isEmpty()) {
        setOverlayVisible(true);
        m_overlay->showMessage(tr("Pick a game first (⚙ menu)"), kHintMessageDuration);
        return;
    }

    const WId active = platform::activeWindow();
    if (active != 0 && active != m_quickNoteBar->winId() && active != m_overlay->winId())
        m_focusBeforeQuickNote = active;

    m_quickNoteBar->popup(m_overlay->isVisible() ? m_overlay->frameGeometry() : QRect());

    // Qt's own activation request may be refused by focus-stealing prevention.
    const WId bar = m_quickNoteBar->winId();
    platform::activateWindow(bar);
    QTimer::singleShot(kActivationRetryDelay, this, [this, bar] {
        if (m_quickNoteBar->isVisible() && !m_quickNoteBar->isActiveWindow())
            platform::activateWindow(bar);
    });
}

void Application::submitQuickNote(const QString &text)
{
    const Result<AddedNote> added = m_notes.addNote(m_context, text);
    if (added)
        m_overlay->showMessage(addedNoteMessage(*added));
    else
        showError(added.error());
    refreshFromDisk();
    returnFocusToGame();
}

void Application::returnFocusToGame()
{
    if (m_focusBeforeQuickNote != 0)
        platform::activateWindow(m_focusBeforeQuickNote);
    m_focusBeforeQuickNote = 0;
}

// --- Windows ------------------------------------------------------------------

void Application::showMainWindow()
{
    if (!m_mainWindow) {
        m_mainWindow = std::make_unique<ui::MainWindow>(m_notes, m_tools, m_runner, m_settings);
        connect(m_mainWindow.get(), &ui::MainWindow::contextSelected, this,
                &Application::selectContext);
        connect(m_mainWindow.get(), &ui::MainWindow::contextRenamed, this,
                &Application::adoptRenamedContext);
        connect(m_mainWindow.get(), &ui::MainWindow::settingsRequested, this,
                &Application::showSettings);
        m_mainWindow->setContext(m_context);
    } else {
        m_mainWindow->reloadFromDisk();
    }
    m_mainWindow->show();
    m_mainWindow->raise();
    m_mainWindow->activateWindow();
    platform::activateWindow(m_mainWindow->winId());

    ui::debug::captureLater(m_mainWindow.get(), u"main.png"_s, 600ms);
    ui::debug::captureLater(m_overlay.get(), u"overlay.png"_s, 600ms, [this] {
        if (qEnvironmentVariableIsSet("FAMILIAR_DEBUG_GRAB_DIALOGS"))
            showDebugDialogs();
    });
}

void Application::showDebugDialogs()
{
    showSettings();
    quitInteractively();
}

// The user moved or renamed the AppImage their applications-menu entry starts:
// point the entry at where it is now.
void Application::followMovedProgram()
{
    const QString program = platform::currentProgram();
    if (auto followed = platform::followMovedProgram(program, ui::appIconImages()); !followed)
        qCWarning(lcApp).noquote() << followed.error();
    else if (*followed)
        qCInfo(lcApp) << "The applications menu entry now starts" << program;
}

void Application::showSettings()
{
    ui::SettingsDialog::Values current;
    current.hotkeys = m_hotkeys.saved();
    current.overlayOpacity = m_settings.overlayOpacity();
    current.recordToolOutput = m_runner.recordsOutput();
    current.canRecordToolOutput = ToolRunner::canRecordOutput();
    current.dataFolder = m_paths.dataDir;
    current.dataFolderFixed = m_paths.dataDirFixed;

    // While the dialog is open the hotkeys are released, so pressing them records
    // them in the key fields instead of triggering their actions.
    m_hotkeys.suspend();

    const auto apply = [this](const ui::SettingsDialog::Values &values) {
        if (QStringList problems = m_hotkeys.trySave(values.hotkeys); !problems.isEmpty())
            return problems;
        m_settings.setOverlayOpacity(values.overlayOpacity);
        if (values.recordToolOutput != m_runner.recordsOutput())
            m_runner.setRecordsOutput(values.recordToolOutput);
        return QStringList();
    };

    QWidget *parent = (m_mainWindow && m_mainWindow->isVisible()) ? m_mainWindow.get() : nullptr;
    ui::SettingsDialog dialog(current, apply, parent);
    connect(&dialog, &ui::SettingsDialog::overlayOpacityPreviewed, m_overlay.get(),
            &ui::Overlay::setBackgroundOpacity);
    bool restartNow = false;
    connect(&dialog, &ui::SettingsDialog::moveDataFolderRequested, this, [&] {
        if (moveDataFolder(&dialog)) {
            restartNow = true;
            dialog.reject();
        }
    });
    dialog.show();
    platform::activateWindow(dialog.winId());
    ui::debug::captureLater(&dialog, u"settings.png"_s, 400ms, [&dialog] { dialog.reject(); });

    if (dialog.exec() != QDialog::Accepted) {
        m_overlay->setBackgroundOpacity(current.overlayOpacity);
        for (const QString &problem : m_hotkeys.applySaved())
            qCWarning(lcHotkeys).noquote() << problem;
    }
    if (restartNow)
        restart();
}

bool Application::moveDataFolder(QWidget *parent)
{
    const QString title = tr("Notes folder");
    const QString current = m_paths.dataDir;
    const QString chosen = QFileDialog::getExistingDirectory(
        parent, tr("Choose where to keep your notes"), QFileInfo(current).absolutePath());
    if (chosen.isEmpty())
        return false;
    const QString target = dataFolderIn(chosen);
    if (QDir::cleanPath(target) == QDir::cleanPath(current))
        return false;

    const auto ask = [&](const QString &question, const QString &details, const QString &yes) {
        QMessageBox box(QMessageBox::Question, title, question, QMessageBox::Cancel, parent);
        box.setInformativeText(details);
        QPushButton *confirm = box.addButton(yes, QMessageBox::AcceptRole);
        box.setDefaultButton(confirm);
        box.exec();
        return box.clickedButton() == confirm;
    };
    const auto remember = [&] {
        m_settings.setDataFolder(QDir::cleanPath(target) == QDir::cleanPath(defaultDataDir())
                                     ? QString()
                                     : target);
    };

    switch (folderContents(target)) {
    case FolderContents::Other:
        ui::showError(parent, title,
                      tr("%1 already has other files in it. Choose an empty folder.").arg(target));
        return false;
    case FolderContents::Familiar:
        // E.g. a synced folder with the notes from another computer.
        if (!ask(tr("Use the notes in %1?").arg(target),
                 tr("That folder already has Familiar notes. Your current notes stay where they "
                    "are, in %1. Familiar restarts to switch.")
                     .arg(current),
                 tr("Use Those Notes")))
            return false;
        remember();
        qCInfo(lcApp) << "Switched to the notes in" << target << "leaving" << current;
        return true;
    case FolderContents::Nothing:
        break;
    }

    if (!ask(tr("Move your notes to %1?").arg(target),
             tr("Familiar copies them there, checks the copy, removes them from %1, and "
                "restarts.")
                 .arg(current),
             tr("Move")))
        return false;
    if (m_mainWindow)
        m_mainWindow->saveEdits();
    if (auto copied = copyDataFolder(current, target); !copied) {
        ui::showError(parent, title, copied.error());
        return false;
    }
    remember();
    qCInfo(lcApp) << "Moved the notes from" << current << "to" << target;
    if (auto removed = removeCopiedDataFolder(current, target); !removed)
        ui::showError(parent, title, removed.error());
    return true;
}

void Application::restart()
{
    m_restarting = true;
    m_server.close(); // so the new instance doesn't hand its request to this one
    const QString program = platform::currentProgram();
    qCInfo(lcApp) << "Restarting";
    if (!QProcess::startDetached(program, {u"main"_s}))
        ui::showError(nullptr, tr("Restart"),
                      tr("Familiar could not start again by itself. Start it from your "
                         "applications menu or %1.")
                          .arg(program));
    QCoreApplication::quit();
}

// --- Quitting -----------------------------------------------------------------

void Application::quitInteractively()
{
    const QList<RunningTool> closing = m_runner.toolsToStopOnQuit();
    QList<RunningTool> toStop;
    if (!closing.isEmpty()) {
        QList<RunningTool> staying = m_runner.running();
        staying.removeIf([](const RunningTool &tool) { return tool.stopOnQuit; });

        QWidget *parent = (m_mainWindow && m_mainWindow->isVisible()) ? m_mainWindow.get()
                                                                      : nullptr;
        ui::QuitDialog dialog(closing, staying, parent);
        dialog.show();
        platform::activateWindow(dialog.winId());
        ui::debug::captureLater(&dialog, u"quit.png"_s, 400ms, [&dialog] { dialog.reject(); });
        if (dialog.exec() != QDialog::Accepted)
            return;
        toStop = dialog.toolsToStop();
    }

    m_runner.stopAndWait(toStop, kQuitGracePeriod);
    m_toolsStoppedForQuit = true;
    QCoreApplication::quit();
}

void Application::onAboutToQuit()
{
    if (m_mainWindow) {
        // When restarting, edits were saved before the notes moved: saving
        // now would write into the old folder.
        if (!m_restarting)
            m_mainWindow->saveEdits();
        if (m_mainWindow->isVisible())
            m_mainWindow->saveWindowState();
    }
    // Restarting leaves tools running; the new instance keeps tracking them.
    // Quitting without asking (`familiar quit`, logging out): apply each tool's
    // "Stop when Familiar quits" option as configured.
    if (!m_toolsStoppedForQuit && !m_restarting)
        m_runner.stopAndWait(m_runner.toolsToStopOnQuit(), kQuitGracePeriod);
    if (!m_restarting)
        qCInfo(lcApp) << "Quit normally";
}

void Application::showError(const QString &message)
{
    qCWarning(lcUi).noquote() << message;
    m_overlay->showMessage(message, kErrorMessageDuration);
}

} // namespace familiar
