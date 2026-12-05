#include "ui/PageEditor.h"

#include "app/Logging.h"
#include "core/NoteStore.h"
#include "core/NoteSyntax.h"
#include "ui/CurrentStateView.h"
#include "ui/ErrorMessage.h"
#include "ui/MarkdownHighlighter.h"
#include "ui/PageView.h"
#include "ui/PasteConversion.h"
#include "ui/Theme.h"

#include <QContextMenuEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QShortcut>
#include <QStackedWidget>
#include <QTextBrowser>
#include <QVBoxLayout>

#include <chrono>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace familiar::ui {
namespace {

constexpr auto kAutosaveDelay = 700ms;
constexpr int kTabWidthInSpaces = 4;

// Equal apart from trailing newlines (which saving normalises).
bool sameContent(QString a, QString b)
{
    while (a.endsWith(u'\n'))
        a.chop(1);
    while (b.endsWith(u'\n'))
        b.chop(1);
    return a == b;
}

// Where a scroll bar is, as a fraction of its range, so switching between
// View and Edit stays at about the same place in the page.
double scrollFraction(const QScrollBar *bar)
{
    return bar->maximum() > 0 ? double(bar->value()) / bar->maximum() : 0.0;
}

void setScrollFraction(QScrollBar *bar, double fraction)
{
    bar->setValue(int(fraction * bar->maximum() + 0.5));
}

// Marks every match of `search` in `widget` (a QTextEdit or QPlainTextEdit),
// and returns the first one.
template<typename TextWidget> QTextCursor markMatches(TextWidget *widget, const QString &search)
{
    QList<QTextEdit::ExtraSelection> selections;
    QTextCursor first;
    if (!search.isEmpty()) {
        QTextEdit::ExtraSelection match;
        match.format.setBackground(theme::color(theme::kAccent));
        match.format.setForeground(widget->palette().color(QPalette::Base));
        const QRegularExpression pattern = syntax::searchPattern(search);
        const QTextDocument *document = widget->document();
        for (QTextCursor found = document->find(pattern); !found.isNull();
             found = document->find(pattern, found)) {
            match.cursor = found;
            selections << match;
            if (first.isNull())
                first = found;
        }
    }
    widget->setExtraSelections(selections);
    return first;
}

const QKeySequence kPastePlainKey(Qt::CTRL | Qt::SHIFT | Qt::Key_V);

// A plain-text editor whose paste keeps the structure of copied web pages:
// HTML on the clipboard is converted to page text (paragraphs, lists, tables,
// links). Ctrl+Shift+V pastes the clipboard's plain text unchanged.
class PageTextEdit final : public QPlainTextEdit {
public:
    using QPlainTextEdit::QPlainTextEdit;

    void pastePlain()
    {
        m_pastePlain = true;
        paste();
        m_pastePlain = false;
    }

protected:
    bool canInsertFromMimeData(const QMimeData *source) const override
    {
        return source->hasHtml() || QPlainTextEdit::canInsertFromMimeData(source);
    }

    void insertFromMimeData(const QMimeData *source) override
    {
        if (m_pastePlain) {
            QPlainTextEdit::insertFromMimeData(source);
            return;
        }
        QString text;
        if (source->hasHtml())
            text = paste::htmlToPageText(source->html());
        if (text.isEmpty() && source->hasText())
            text = paste::tidyPlainText(source->text());
        if (text.isEmpty()) {
            QPlainTextEdit::insertFromMimeData(source);
            return;
        }
        textCursor().insertText(text);
        ensureCursorVisible();
    }

    // Copies as plain text only, so text copied from a page pastes back unchanged.
    QMimeData *createMimeDataFromSelection() const override
    {
        auto *mime = new QMimeData;
        mime->setText(textCursor().selectedText().replace(QChar::ParagraphSeparator, u'\n'));
        return mime;
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        if (!isReadOnly() && QKeySequence(event->keyCombination()) == kPastePlainKey) {
            pastePlain();
            event->accept();
            return;
        }
        QPlainTextEdit::keyPressEvent(event);
    }

    void contextMenuEvent(QContextMenuEvent *event) override
    {
        QMenu *menu = createStandardContextMenu(event->pos());
        auto *pastePlainAction = new QAction(tr("Paste as Plain Text"), menu);
        pastePlainAction->setShortcut(kPastePlainKey);
        pastePlainAction->setEnabled(!isReadOnly() && canPaste());
        connect(pastePlainAction, &QAction::triggered, this, &PageTextEdit::pastePlain);
        // Right after the standard Paste entry.
        const QList<QAction *> actions = menu->actions();
        QAction *after = nullptr;
        for (qsizetype i = 0; i + 1 < actions.size(); ++i) {
            if (actions[i]->objectName() == u"edit-paste"_s)
                after = actions[i + 1];
        }
        if (after)
            menu->insertAction(after, pastePlainAction);
        else
            menu->addAction(pastePlainAction);
        menu->exec(event->globalPos());
        delete menu;
    }

private:
    bool m_pastePlain = false;
};

} // namespace

PageEditor::PageEditor(NoteStore &notes, QWidget *parent) : QWidget(parent), m_notes(notes)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 0, 0, 0);

    auto *header = new QHBoxLayout;
    m_title = new QLabel(this);
    m_title->setStyleSheet(u"font-size: 14pt; font-weight: 600;"_s);
    m_saveState = new QLabel(this);
    m_saveState->setStyleSheet(theme::textColor(theme::kMuted));
    m_clearDone = new QPushButton(tr("Clear done items"), this);
    connect(m_clearDone, &QPushButton::clicked, this, &PageEditor::clearDoneItems);
    header->addWidget(m_title);
    header->addStretch();
    header->addWidget(m_saveState);
    header->addWidget(m_clearDone);
    m_modeButton = new QPushButton(this);
    connect(m_modeButton, &QPushButton::clicked, this, [this] { setViewing(!m_viewing); });
    header->addWidget(m_modeButton);
    layout->addLayout(header);

    m_editor = new PageTextEdit(this);
    QFont font = m_editor->font();
    font.setPointSizeF(font.pointSizeF() + 1);
    m_editor->setFont(font);
    m_editor->setTabStopDistance(QFontMetricsF(font).horizontalAdvance(u' ') * kTabWidthInSpaces);
    new MarkdownHighlighter(m_editor->document());
    connect(m_editor, &QPlainTextEdit::textChanged, this, &PageEditor::onTextChanged);

    m_viewer = new QTextBrowser(this);
    m_viewer->setFont(font);
    m_viewer->setOpenExternalLinks(true);
    m_viewer->document()->setDocumentMargin(8);
    QPalette viewerPalette = m_viewer->palette();
    viewerPalette.setColor(QPalette::Link, theme::color(theme::kInfo));
    viewerPalette.setColor(QPalette::LinkVisited, theme::color(theme::kInfo));
    m_viewer->setPalette(viewerPalette);

    m_checklist = new CurrentStateView(m_notes, this);
    connect(m_checklist, &CurrentStateView::statusMessage, this, &PageEditor::statusMessage);

    m_stack = new QStackedWidget(this);
    m_stack->addWidget(m_viewer);
    m_stack->addWidget(m_editor);
    m_stack->addWidget(m_checklist);
    layout->addWidget(m_stack, 1);
    setViewing(true);

    m_autosave.setSingleShot(true);
    m_autosave.setInterval(kAutosaveDelay);
    connect(&m_autosave, &QTimer::timeout, this, &PageEditor::save);
    auto *saveShortcut = new QShortcut(QKeySequence::Save, this);
    connect(saveShortcut, &QShortcut::activated, this, &PageEditor::save);
}

void PageEditor::setContext(const QString &context)
{
    save();
    m_context = context;
    m_slug.clear();
    m_checklist->setContext(context);
    setViewing(true);
}

void PageEditor::openPage(const QString &slug)
{
    save();
    m_slug = slug;
    const bool isCurrentState = slug == NoteStore::kCurrentStateSlug;
    m_title->setText(isCurrentState ? m_notes.pageTitle(m_context, slug)
                                    : u"#"_s + m_notes.pageTitle(m_context, slug));
    m_clearDone->setVisible(isCurrentState);
    m_modeButton->setVisible(!isCurrentState);
    setSaveState({});
    m_dirty = false;
    showText(QString());
    if (isCurrentState) {
        // A checklist, not Markdown text: no Edit mode.
        m_checklist->reload();
        m_stack->setCurrentWidget(m_checklist);
        return;
    }
    setViewing(true);
    reloadFromDisk();
    highlightSearch(true);
}

void PageEditor::reloadFromDisk()
{
    if (isCurrentState()) {
        m_checklist->reload();
        return;
    }
    if (m_context.isEmpty() || m_slug.isEmpty() || m_dirty)
        return; // never overwrite unsaved typing
    QString text = m_notes.readPage(m_context, m_slug);
    if (text.isEmpty() && m_slug == NoteStore::kCurrentStateSlug)
        text = u"# Now\n\n"_s;
    if (sameContent(text, m_editor->toPlainText()))
        return;

    const int cursor = m_editor->textCursor().position();
    showText(text);
    QTextCursor restored = m_editor->textCursor();
    restored.setPosition(std::min(cursor, int(m_editor->document()->characterCount() - 1)));
    m_editor->setTextCursor(restored);
    setSaveState({});
}

void PageEditor::save()
{
    m_autosave.stop();
    if (!m_dirty || m_context.isEmpty() || m_slug.isEmpty())
        return;
    if (auto ok = m_notes.writePage(m_context, m_slug, m_editor->toPlainText()); !ok) {
        setSaveState(tr("Not saved"));
        qCWarning(lcUi).noquote() << ok.error();
        emit statusMessage(ok.error());
        return;
    }
    m_dirty = false;
    setSaveState(tr("Saved"));
}

bool PageEditor::isCurrentState() const
{
    return m_slug == NoteStore::kCurrentStateSlug;
}

void PageEditor::clearDoneItems()
{
    save();
    const Result<int> removed = m_notes.clearDoneItems(m_context);
    if (!removed) {
        showError(this, tr("Clear done items"), removed.error());
        return;
    }
    emit statusMessage(*removed > 0 ? tr("Removed %n done item(s)", nullptr, *removed)
                                    : tr("No done items to remove"));
    reloadFromDisk();
}

void PageEditor::setViewing(bool viewing)
{
    if (isCurrentState())
        return; // always the checklist
    const bool changed = viewing != m_viewing;
    if (viewing)
        save();
    const double fraction = scrollFraction(
        (m_viewing ? m_viewer->verticalScrollBar() : m_editor->verticalScrollBar()));
    m_viewing = viewing;
    m_modeButton->setText(viewing ? tr("Edit") : tr("View"));
    m_modeButton->setToolTip(viewing ? tr("Edit this page as Markdown")
                                     : tr("Show this page formatted"));
    refreshView();
    m_stack->setCurrentWidget(viewing ? static_cast<QWidget *>(m_viewer) : m_editor);
    if (!changed)
        return;
    QScrollBar *bar = viewing ? m_viewer->verticalScrollBar() : m_editor->verticalScrollBar();
    setScrollFraction(bar, fraction);
    if (!viewing)
        m_editor->setFocus();
}

void PageEditor::setSearchText(const QString &text)
{
    if (text == m_search)
        return;
    m_search = text;
    m_checklist->setSearchText(text);
    highlightSearch(true);
}

void PageEditor::highlightSearch(bool scrollToFirst)
{
    const QTextCursor inView = markMatches(m_viewer, m_search);
    const QTextCursor inEditor = markMatches(m_editor, m_search);
    if (!scrollToFirst)
        return;
    if (m_viewing && !inView.isNull()) {
        m_viewer->setTextCursor(inView);
        m_viewer->ensureCursorVisible();
    } else if (!m_viewing && !inEditor.isNull()) {
        m_editor->setTextCursor(inEditor);
        m_editor->ensureCursorVisible();
    }
}

void PageEditor::refreshView()
{
    if (!m_viewing)
        return;
    QScrollBar *bar = m_viewer->verticalScrollBar();
    const int position = bar->value();
    pageview::renderPage(*m_viewer->document(), m_editor->toPlainText(), m_editor->font());
    bar->setValue(position); // keep the reading position when a quick note reloads the page
    markMatches(m_viewer, m_search);
}

void PageEditor::onTextChanged()
{
    if (m_loading)
        return;
    m_dirty = true;
    setSaveState(tr("Editing…"));
    m_autosave.start();
}

void PageEditor::showText(const QString &text)
{
    m_loading = true;
    m_editor->setPlainText(text);
    m_loading = false;
    refreshView();
    highlightSearch(false);
}

void PageEditor::setSaveState(const QString &text)
{
    m_saveState->setText(text);
}

} // namespace familiar::ui
