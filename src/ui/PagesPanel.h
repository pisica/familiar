#pragma once

#include <QWidget>

class QLineEdit;
class QListWidget;

namespace familiar {
class NoteStore;
}

namespace familiar::ui {

// The selected game's pages: the current state pinned first, then one page per
// tag. Selecting a page opens it; the context menu renames, merges and deletes.
// Typing in the search box lists only the pages whose name or text matches.
class PagesPanel final : public QWidget {
    Q_OBJECT

public:
    explicit PagesPanel(NoteStore &notes, QWidget *parent = nullptr);

    // Shows the context's pages and selects its current state.
    void setContext(const QString &context);
    // Refreshes titles and counts, keeping the selection.
    void reload();
    [[nodiscard]] QString selectedSlug() const;
    [[nodiscard]] QString searchText() const;

signals:
    void pageSelected(const QString &slug);
    // Emitted synchronously before pages are renamed, merged or deleted, so the
    // editor can save unsaved changes first.
    void aboutToModifyPages();
    void clearDoneRequested();
    void statusMessage(const QString &message);
    // The search text changed (empty when the search is cleared).
    void searchChanged(const QString &text);

private:
    void select(const QString &slug);
    void showSearchResults();
    void showPageMenu(const QPoint &position);
    void createPage();
    void renamePage(const QString &slug, const QString &title);
    void mergePage(const QString &slug, const QString &title);
    void deletePage(const QString &slug, const QString &title);

    NoteStore &m_notes;
    QString m_context;
    QString m_selectedSlug;
    QLineEdit *m_search = nullptr;
    QListWidget *m_list = nullptr;
};

} // namespace familiar::ui
