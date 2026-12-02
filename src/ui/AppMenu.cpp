#include "ui/AppMenu.h"

#include "app/ToolRunner.h"
#include "core/NoteStore.h"

#include <QActionGroup>

namespace familiar::ui {

AppMenu::AppMenu(const NoteStore &notes, ToolRunner &runner, StateProvider state, QWidget *parent)
    : QMenu(parent),
      m_notes(notes),
      m_runner(runner),
      m_state(std::move(state))
{
    connect(this, &QMenu::aboutToShow, this, &AppMenu::rebuild);
}

void AppMenu::rebuild()
{
    clear();
    const State state = m_state();

    QAction *overlay = addAction(tr("Show overlay"));
    overlay->setCheckable(true);
    overlay->setChecked(state.overlayVisible);
    connect(overlay, &QAction::toggled, this, &AppMenu::overlayVisibilityRequested);

    QAction *quickNote = addAction(tr("Quick note"), this, &AppMenu::quickNoteRequested);
    if (!state.quickNoteShortcut.isEmpty())
        quickNote->setText(tr("Quick note") + u'\t' + state.quickNoteShortcut);
    addAction(tr("Main window"), this, &AppMenu::mainWindowRequested);
    addSeparator();

    addGamesMenu(state);
    addRunningToolsMenu(state);
    addSeparator();

    addAction(tr("Open notes folder"), this, &AppMenu::notesFolderRequested);
    addAction(tr("Settings…"), this, &AppMenu::settingsRequested);
    addSeparator();
    addAction(tr("Quit"), this, &AppMenu::quitRequested);
}

void AppMenu::addGamesMenu(const State &state)
{
    QMenu *games = addMenu(state.context.isEmpty() ? tr("Game")
                                                   : tr("Game: %1").arg(state.context));
    auto *group = new QActionGroup(games);
    const QStringList contexts = m_notes.contexts();
    if (contexts.isEmpty())
        games->addAction(tr("No games yet"))->setEnabled(false);
    for (const QString &context : contexts) {
        QAction *action = games->addAction(context);
        action->setCheckable(true);
        action->setChecked(context == state.context);
        group->addAction(action);
        connect(action, &QAction::triggered, this,
                [this, context] { emit contextRequested(context); });
    }
    games->addSeparator();
    games->addAction(tr("New game…"), this, &AppMenu::newContextRequested);
}

void AppMenu::addRunningToolsMenu(const State &state)
{
    const QList<RunningTool> running = m_runner.running();
    QMenu *tools = addMenu(running.isEmpty() ? tr("Running tools")
                                             : tr("Running tools (%1)").arg(running.size()));
    tools->setEnabled(!running.isEmpty());
    for (const RunningTool &tool : running) {
        const QString label = tool.context == state.context
            ? tr("Stop %1").arg(tool.name)
            : tr("Stop %1  (%2)").arg(tool.name, tool.context);
        tools->addAction(label, this, [this, context = tool.context, id = tool.toolId] {
            m_runner.stop(context, id);
        });
    }
    if (running.size() > 1) {
        tools->addSeparator();
        tools->addAction(tr("Stop all"), this, [this] {
            for (const RunningTool &tool : m_runner.running())
                m_runner.stop(tool.context, tool.toolId);
        });
    }
}

} // namespace familiar::ui
