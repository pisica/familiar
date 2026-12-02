#pragma once

#include <QTimer>
#include <QWidget>

class QLabel;
class QPlainTextEdit;
class QPushButton;

namespace familiar {
class NoteStore;
}

namespace familiar::ui {

// Edits one page as Markdown. Changes are saved automatically shortly after
// typing stops, and whenever another page, game or window takes over.
class PageEditor final : public QWidget {
    Q_OBJECT

public:
    explicit PageEditor(NoteStore &notes, QWidget *parent = nullptr);

    void setContext(const QString &context);
    void openPage(const QString &slug);
    // Picks up changes made on disk, unless there are unsaved edits.
    void reloadFromDisk();
    // Saves unsaved edits now.
    void save();
    void clearDoneItems();

signals:
    void statusMessage(const QString &message);

private:
    void onTextChanged();
    void showText(const QString &text);
    void setSaveState(const QString &text);

    NoteStore &m_notes;
    QString m_context;
    QString m_slug;
    bool m_dirty = false;
    bool m_loading = false; // text is being replaced programmatically

    QLabel *m_title = nullptr;
    QLabel *m_saveState = nullptr;
    QPushButton *m_clearDone = nullptr;
    QPlainTextEdit *m_editor = nullptr;
    QTimer m_autosave;
};

} // namespace familiar::ui
