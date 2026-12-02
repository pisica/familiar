#pragma once

#include <QMenu>

#include <functional>

namespace familiar {
class NoteStore;
class ToolRunner;
} // namespace familiar

namespace familiar::ui {

// The app's menu, shared by the tray icon and the overlay's ⚙ button. It is
// rebuilt each time it opens, so it always reflects the current state.
class AppMenu final : public QMenu {
    Q_OBJECT

public:
    struct State {
        QString context;
        bool overlayVisible = true;
        QString quickNoteShortcut;
    };
    using StateProvider = std::function<State()>;

    AppMenu(const NoteStore &notes, ToolRunner &runner, StateProvider state,
            QWidget *parent = nullptr);

signals:
    void overlayVisibilityRequested(bool visible);
    void quickNoteRequested();
    void mainWindowRequested();
    void contextRequested(const QString &context);
    void newContextRequested();
    void notesFolderRequested();
    void settingsRequested();
    void quitRequested();

private:
    void rebuild();
    void addGamesMenu(const State &state);
    void addRunningToolsMenu(const State &state);

    const NoteStore &m_notes;
    ToolRunner &m_runner;
    StateProvider m_state;
};

} // namespace familiar::ui
