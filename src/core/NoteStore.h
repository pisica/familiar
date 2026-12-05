#pragma once

#include "core/Result.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

namespace familiar {

// One checklist line of a context's current state.
struct NowItem {
    int line = -1; // 0-based line in the current-state file
    bool done = false;
    QString text;
};

// A tag page: one Markdown file per tag.
struct PageInfo {
    QString slug; // file name without ".md"
    QString title;
    int noteCount = 0;
    QDateTime modified;
};

// A page whose name or text contains a search.
struct PageMatch {
    QString slug;
    QString title;
    int count = 0; // occurrences in the page, its title included
    QString
        snippet; // the first match in the text, with some context; empty if only the title matched
};

// Where a quick note ended up.
struct AddedNote {
    QStringList pages;        // titles of the tag pages written to
    QStringList createdPages; // the subset of `pages` that didn't exist before

    [[nodiscard]] bool wentToCurrentState() const { return pages.isEmpty(); }
};

// Plain-file storage for every game context:
//
//   <root>/contexts/<Context Name>/_now.md    current state (a checklist)
//   <root>/contexts/<Context Name>/<tag>.md   one page per tag
//
// Files are plain Markdown and may be edited by hand at any time; every read
// goes to disk, so external changes are always picked up.
class NoteStore {
    Q_DECLARE_TR_FUNCTIONS(familiar::NoteStore)

public:
    // The current state is a page like any other, with this reserved slug.
    static inline const QString kCurrentStateSlug = QStringLiteral("_now");

    enum class TrashMode {
        System,  // the desktop trash (falls back to Internal where there is none)
        Internal // <root>/.trash
    };

    explicit NoteStore(const QString &rootDir);

    void setTrashMode(TrashMode mode) { m_trashMode = mode; }

    // --- Layout -------------------------------------------------------------
    [[nodiscard]] QString rootDir() const { return m_root; }
    [[nodiscard]] QString contextsDir() const;
    [[nodiscard]] QString contextDir(const QString &context) const;
    [[nodiscard]] QString pageFile(const QString &context, const QString &slug) const;
    [[nodiscard]] QString currentStateFile(const QString &context) const;

    // --- Game contexts ------------------------------------------------------
    [[nodiscard]] QStringList contexts() const;
    [[nodiscard]] bool hasContext(const QString &context) const;
    // The stored name of the game matching `name` regardless of case (and of
    // characters that can't be stored), if there is one.
    [[nodiscard]] std::optional<QString> findContext(const QString &name) const;
    // Both return the context's name as stored (sanitized for the file system).
    // Names must be unique ignoring case: "Diablo IV" and "diablo iv" are one game.
    [[nodiscard]] Result<QString> createContext(const QString &name);
    [[nodiscard]] Result<QString> renameContext(const QString &context, const QString &newName);
    [[nodiscard]] Result<> deleteContext(const QString &context);

    // --- Current state ------------------------------------------------------
    [[nodiscard]] QList<NowItem> currentState(const QString &context) const;
    [[nodiscard]] int openItemCount(const QString &context) const;
    // The item functions below fail if the item's line changed since `item`
    // was read. Item text is kept to one line.
    [[nodiscard]] Result<> setItemDone(const QString &context, const NowItem &item, bool done);
    // Adds an open item at the end, as written: tags are not read.
    [[nodiscard]] Result<> addItem(const QString &context, const QString &text);
    [[nodiscard]] Result<> setItemText(const QString &context, const NowItem &item,
                                       const QString &text);
    [[nodiscard]] Result<> deleteItem(const QString &context, const NowItem &item);
    // Lines of the current-state file that are neither items, blank, nor its
    // "# " title (added by editing the file by hand). They are kept, not shown.
    [[nodiscard]] int unreadableLineCount(const QString &context) const;
    // Returns how many ticked items were removed.
    [[nodiscard]] Result<int> clearDoneItems(const QString &context);

    // --- Pages --------------------------------------------------------------
    [[nodiscard]] QList<PageInfo> pages(const QString &context) const;
    [[nodiscard]] QString pageTitle(const QString &context, const QString &slug) const;
    [[nodiscard]] QString readPage(const QString &context, const QString &slug) const;
    // Pages (the current state included) whose title or text contains `query`,
    // ignoring case: most matches first.
    [[nodiscard]] QList<PageMatch> searchPages(const QString &context, const QString &query) const;
    [[nodiscard]] Result<> writePage(const QString &context, const QString &slug,
                                     const QString &text);
    // Returns the new page's slug.
    [[nodiscard]] Result<QString> createPage(const QString &context, const QString &title);
    // Returns the page's (possibly new) slug. Refuses to overwrite another page.
    [[nodiscard]] Result<QString> renamePage(const QString &context, const QString &slug,
                                             const QString &newTitle);
    // Appends the notes of `fromSlug` to `intoSlug`, then deletes `fromSlug`.
    [[nodiscard]] Result<> mergePage(const QString &context, const QString &fromSlug,
                                     const QString &intoSlug);
    [[nodiscard]] Result<> deletePage(const QString &context, const QString &slug);

    // --- Quick notes --------------------------------------------------------
    // Without tags the note goes to the current state; with tags, to each tag's
    // page, creating pages that don't exist yet.
    [[nodiscard]] Result<AddedNote> addNote(const QString &context, const QString &input);

private:
    [[nodiscard]] Result<> requireContext(const QString &context) const;
    // The current-state file's lines, if `item` is still on its line as read.
    [[nodiscard]] Result<QStringList> linesWithItem(const QString &context,
                                                    const NowItem &item) const;
    [[nodiscard]] Result<> moveToTrash(const QString &path);

    QString m_root;
    TrashMode m_trashMode = TrashMode::System;
};

} // namespace familiar
