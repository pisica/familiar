#pragma once

#include "core/NoteStore.h"

#include <QWidget>

class QLabel;
class QLineEdit;
class QScrollArea;
class QVBoxLayout;

namespace familiar::ui {

class ItemRow;

// The current state as a checklist. Each item is a row: its checkbox ticks or
// unticks it, clicking its text edits it (Enter or clicking away saves, Escape
// cancels), and ✕ deletes it. A field at the bottom adds an item.
//
// Only the item lines of the file are shown. Other lines (added by editing the
// file by hand) are left as they are, and a notice says how many there are.
class CurrentStateView final : public QWidget {
    Q_OBJECT

public:
    explicit CurrentStateView(NoteStore &notes, QWidget *parent = nullptr);

    void setContext(const QString &context);
    // Picks up changes made on disk. While an item's text is being edited,
    // that text is kept, and a change in the number of items waits until the
    // edit ends.
    void reload();
    // Highlights the items containing `text` (ignoring case) and scrolls to
    // the first; empty clears the highlight.
    void setSearchText(const QString &text);

signals:
    void statusMessage(const QString &message);

private:
    void rebuildRows();
    void updateNotice();
    void apply(const Result<> &result);
    void addItem();
    void editEnded();
    void highlightSearch(bool scrollToFirst);
    [[nodiscard]] bool isEditing() const;

    NoteStore &m_notes;
    QString m_context;
    QString m_search;
    QList<NowItem> m_items;
    QList<ItemRow *> m_rows;
    bool m_reloadPending = false;

    QLabel *m_notice = nullptr;
    QScrollArea *m_scroll = nullptr;
    QVBoxLayout *m_rowsLayout = nullptr;
    QLabel *m_empty = nullptr;
    QLineEdit *m_add = nullptr;
};

} // namespace familiar::ui
