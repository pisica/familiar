#include "ui/PagesPanel.h"

#include "core/NoteStore.h"
#include "core/NoteSyntax.h"
#include "ui/Widgets.h"

#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QShortcut>
#include <QSignalBlocker>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace familiar::ui {
namespace {
constexpr int kSlugRole = Qt::UserRole;
} // namespace

PagesPanel::PagesPanel(NoteStore &notes, QWidget *parent) : QWidget(parent), m_notes(notes)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(sectionLabel(tr("PAGES"), this));

    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(tr("Search pages"));
    m_search->setClearButtonEnabled(true);
    connect(m_search, &QLineEdit::textChanged, this, [this] {
        reload();
        emit searchChanged(searchText());
    });
    auto *clearSearch = new QShortcut(QKeySequence(Qt::Key_Escape), m_search);
    clearSearch->setContext(Qt::WidgetShortcut);
    connect(clearSearch, &QShortcut::activated, m_search, &QLineEdit::clear);
    layout->addWidget(m_search);

    m_list = new QListWidget(this);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); // long snippets end in "…"
    m_list->setTextElideMode(Qt::ElideRight);
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_list, &QListWidget::customContextMenuRequested, this, &PagesPanel::showPageMenu);
    connect(m_list, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *current) {
        if (current)
            select(current->data(kSlugRole).toString());
    });
    layout->addWidget(m_list, 1);

    auto *buttons = new QHBoxLayout;
    auto *add = new QPushButton(tr("+ New page"), this);
    connect(add, &QPushButton::clicked, this, &PagesPanel::createPage);
    buttons->addWidget(add);
    buttons->addStretch();
    layout->addLayout(buttons);
}

void PagesPanel::setContext(const QString &context)
{
    m_context = context;
    m_selectedSlug.clear();
    m_search->clear(); // also reloads
    reload();
    if (!context.isEmpty())
        select(NoteStore::kCurrentStateSlug);
}

QString PagesPanel::selectedSlug() const
{
    return m_selectedSlug;
}

QString PagesPanel::searchText() const
{
    return m_search->text().trimmed();
}

void PagesPanel::reload()
{
    const QSignalBlocker blocker(m_list);
    m_list->clear();
    if (m_context.isEmpty())
        return;
    if (!searchText().isEmpty()) {
        showSearchResults();
        return;
    }

    auto *currentState = new QListWidgetItem(
        tr("★  Current state   (%1)").arg(m_notes.openItemCount(m_context)), m_list);
    currentState->setData(kSlugRole, NoteStore::kCurrentStateSlug);
    QFont bold = currentState->font();
    bold.setBold(true);
    currentState->setFont(bold);

    for (const PageInfo &page : m_notes.pages(m_context)) {
        auto *item = new QListWidgetItem(u"#%1   (%2)"_s.arg(page.title).arg(page.noteCount),
                                         m_list);
        item->setData(kSlugRole, page.slug);
        item->setToolTip(
            tr("Last changed %1").arg(QLocale().toString(page.modified, QLocale::ShortFormat)));
    }

    for (int row = 0; row < m_list->count(); ++row) {
        if (m_list->item(row)->data(kSlugRole).toString() == m_selectedSlug)
            m_list->setCurrentRow(row);
    }
}

void PagesPanel::showSearchResults()
{
    const QList<PageMatch> matches = m_notes.searchPages(m_context, searchText());
    if (matches.isEmpty()) {
        auto *none = new QListWidgetItem(tr("No pages match"), m_list);
        none->setFlags(Qt::NoItemFlags);
        return;
    }
    for (const PageMatch &match : matches) {
        const QString name = match.slug == NoteStore::kCurrentStateSlug ? u"★  "_s + match.title
                                                                        : u"#"_s + match.title;
        QString text = name + u"   "_s
            + (match.count == 1 ? tr("(1 match)") : tr("(%1 matches)").arg(match.count));
        if (!match.snippet.isEmpty())
            text += u"\n      "_s + match.snippet;
        auto *item = new QListWidgetItem(text, m_list);
        item->setData(kSlugRole, match.slug);
        item->setToolTip(match.snippet);
        if (match.slug == m_selectedSlug)
            m_list->setCurrentItem(item);
    }
}

void PagesPanel::select(const QString &slug)
{
    {
        const QSignalBlocker blocker(m_list);
        for (int row = 0; row < m_list->count(); ++row) {
            if (m_list->item(row)->data(kSlugRole).toString() == slug)
                m_list->setCurrentRow(row);
        }
    }
    if (slug == m_selectedSlug)
        return;
    m_selectedSlug = slug;
    emit pageSelected(slug);
}

void PagesPanel::showPageMenu(const QPoint &position)
{
    const QListWidgetItem *item = m_list->itemAt(position);
    if (!item)
        return;
    const QString slug = item->data(kSlugRole).toString();

    QMenu menu(this);
    if (slug == NoteStore::kCurrentStateSlug) {
        menu.addAction(tr("Clear done items"), this, [this] {
            select(NoteStore::kCurrentStateSlug);
            emit clearDoneRequested();
        });
    } else {
        const QString title = m_notes.pageTitle(m_context, slug);
        menu.addAction(tr("Rename…"), this, [this, slug, title] { renamePage(slug, title); });
        QAction *merge = menu.addAction(tr("Merge into…"), this,
                                        [this, slug, title] { mergePage(slug, title); });
        merge->setEnabled(m_notes.pages(m_context).size() > 1);
        menu.addSeparator();
        menu.addAction(tr("Delete…"), this, [this, slug, title] { deletePage(slug, title); });
    }
    menu.exec(m_list->viewport()->mapToGlobal(position));
}

void PagesPanel::createPage()
{
    bool ok = false;
    const QString title = QInputDialog::getText(this, tr("New page"),
                                                tr("Page name (used as its #tag):"),
                                                QLineEdit::Normal, {}, &ok)
                              .trimmed();
    if (!ok || title.isEmpty())
        return;
    const Result<QString> slug = m_notes.createPage(m_context, title);
    if (!slug) {
        QMessageBox::warning(this, tr("New page"), slug.error());
        return;
    }
    reload();
    select(*slug);
}

void PagesPanel::renamePage(const QString &slug, const QString &title)
{
    bool ok = false;
    const QString newTitle = QInputDialog::getText(this, tr("Rename page"), tr("New name:"),
                                                   QLineEdit::Normal, title, &ok)
                                 .trimmed();
    if (!ok || newTitle.isEmpty() || newTitle == title)
        return;
    emit aboutToModifyPages();
    const Result<QString> newSlug = m_notes.renamePage(m_context, slug, newTitle);
    if (!newSlug) {
        QMessageBox::warning(this, tr("Rename page"), newSlug.error());
        return;
    }
    const bool wasSelected = slug == m_selectedSlug;
    if (wasSelected)
        m_selectedSlug.clear(); // the old slug no longer exists
    reload();
    if (wasSelected)
        select(*newSlug);
}

void PagesPanel::mergePage(const QString &slug, const QString &title)
{
    QStringList titles;
    QStringList slugs;
    for (const PageInfo &page : m_notes.pages(m_context)) {
        if (page.slug != slug) {
            titles << page.title;
            slugs << page.slug;
        }
    }
    bool ok = false;
    const QString target = QInputDialog::getItem(this, tr("Merge page"),
                                                 tr("Move the notes of #%1 into:").arg(title),
                                                 titles, 0, false, &ok);
    if (!ok)
        return;
    const QString targetSlug = slugs.value(titles.indexOf(target));

    emit aboutToModifyPages();
    if (auto merged = m_notes.mergePage(m_context, slug, targetSlug); !merged) {
        QMessageBox::warning(this, tr("Merge page"), merged.error());
        return;
    }
    const bool affectsSelection = m_selectedSlug == slug || m_selectedSlug == targetSlug;
    if (affectsSelection)
        m_selectedSlug.clear();
    reload();
    if (affectsSelection)
        select(targetSlug);
}

void PagesPanel::deletePage(const QString &slug, const QString &title)
{
    const auto answer = QMessageBox::question(this, tr("Delete page"),
                                              tr("Move #%1 to the trash?").arg(title));
    if (answer != QMessageBox::Yes)
        return;
    emit aboutToModifyPages();
    if (auto deleted = m_notes.deletePage(m_context, slug); !deleted) {
        QMessageBox::warning(this, tr("Delete page"), deleted.error());
        return;
    }
    const bool wasSelected = slug == m_selectedSlug;
    reload();
    if (wasSelected)
        select(NoteStore::kCurrentStateSlug);
}

} // namespace familiar::ui
