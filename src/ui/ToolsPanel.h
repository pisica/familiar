#pragma once

#include "core/Tool.h"

#include <QList>
#include <QWidget>

class QListWidget;
class QListWidgetItem;
class QPushButton;

namespace familiar {
class NoteStore;
class ToolRunner;
class ToolStore;
} // namespace familiar

namespace familiar::ui {

// The selected game's tools (start, stop, open, add, edit, remove), plus the
// "Also running" list: tools still running that aren't in that list (other
// games, deleted games, removed tools), so they can always be stopped.
class ToolsPanel final : public QWidget {
    Q_OBJECT

public:
    ToolsPanel(const NoteStore &notes, ToolStore &tools, ToolRunner &runner,
               QWidget *parent = nullptr);

    void setContext(const QString &context);
    void reload();

signals:
    void statusMessage(const QString &message);

private:
    void reloadTools();
    void reloadAlsoRunning();
    void launch(const Tool &tool);
    void editTool(const Tool &tool);
    void removeTool(const Tool &tool);
    void showToolMenu(const QPoint &position);
    [[nodiscard]] const Tool *toolForItem(const QListWidgetItem *item) const;

    const NoteStore &m_notes;
    ToolStore &m_toolStore;
    ToolRunner &m_runner;
    QString m_context;
    QList<Tool> m_tools; // as last loaded

    QListWidget *m_toolList = nullptr;
    QPushButton *m_startAll = nullptr;
    QWidget *m_alsoRunningSection = nullptr;
    QListWidget *m_alsoRunningList = nullptr;
};

} // namespace familiar::ui
