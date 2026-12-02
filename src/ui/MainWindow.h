#pragma once

#include <QMainWindow>

class QComboBox;
class QLabel;
class QSplitter;
class QToolButton;

namespace familiar {
class NoteStore;
class Settings;
class ToolRunner;
class ToolStore;
} // namespace familiar

namespace familiar::ui {

class PageEditor;
class PagesPanel;
class ToolsPanel;

// The main window: pick a game, launch its tools, browse and edit its pages.
// Closing it only hides it; Familiar keeps running with the overlay.
class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    MainWindow(NoteStore &notes, ToolStore &tools, ToolRunner &runner, Settings &settings,
               QWidget *parent = nullptr);

    void setContext(const QString &context);
    // Files changed on disk (quick note, overlay tick, another editor).
    void reloadFromDisk();
    // Saves unsaved editor changes now.
    void saveEdits();
    // Remembers the window's size, position and layout for next time.
    void saveWindowState();

signals:
    void contextSelected(const QString &context);
    // The selected game was renamed (it stays selected).
    void contextRenamed(const QString &newName);
    void settingsRequested();

protected:
    void closeEvent(QCloseEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    QWidget *createContextBar();
    void reloadContexts();
    void createContext();
    void renameContext();
    void deleteContext();
    void showStatus(const QString &message);

    NoteStore &m_notes;
    ToolRunner &m_runner;
    Settings &m_settings;
    QString m_context;

    QComboBox *m_contextBox = nullptr;
    QToolButton *m_contextActions = nullptr;
    QWidget *m_body = nullptr;
    QLabel *m_emptyHint = nullptr;
    QSplitter *m_splitter = nullptr;
    ToolsPanel *m_tools = nullptr;
    PagesPanel *m_pages = nullptr;
    PageEditor *m_editor = nullptr;
};

} // namespace familiar::ui
