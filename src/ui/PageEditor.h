#pragma once

#include <QTimer>
#include <QWidget>

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QStackedWidget;
class QTextBrowser;

namespace familiar {
class NoteStore;
}

namespace familiar::ui {

class CurrentStateView;

// Shows one page formatted (View) or edits it as Markdown (Edit); a button
// switches between the two, and pages open in View. The current state is
// shown as a checklist instead (see CurrentStateView), with no Edit mode. Edits are saved
// automatically shortly after typing stops, when switching to View, and
// whenever another page, game or window takes over.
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
    void setViewing(bool viewing);
    [[nodiscard]] bool isViewing() const { return m_viewing; }
    // Highlights `text` in the page (ignoring case) and scrolls to its first
    // match; empty clears the highlight.
    void setSearchText(const QString &text);

signals:
    void statusMessage(const QString &message);

private:
    void onTextChanged();
    void showText(const QString &text);
    void setSaveState(const QString &text);
    void refreshView();
    void highlightSearch(bool scrollToFirst);
    [[nodiscard]] bool isCurrentState() const;

    NoteStore &m_notes;
    QString m_context;
    QString m_slug;
    QString m_search;
    bool m_dirty = false;
    bool m_loading = false; // text is being replaced programmatically
    bool m_viewing = true;

    QLabel *m_title = nullptr;
    QLabel *m_saveState = nullptr;
    QPushButton *m_clearDone = nullptr;
    QPushButton *m_modeButton = nullptr;
    QStackedWidget *m_stack = nullptr;
    QPlainTextEdit *m_editor = nullptr;
    QTextBrowser *m_viewer = nullptr;
    CurrentStateView *m_checklist = nullptr;
    QTimer m_autosave;
};

} // namespace familiar::ui
