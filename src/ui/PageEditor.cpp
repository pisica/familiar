#include "ui/PageEditor.h"

#include "core/NoteStore.h"
#include "ui/MarkdownHighlighter.h"
#include "ui/Theme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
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
    layout->addLayout(header);

    m_editor = new QPlainTextEdit(this);
    QFont font = m_editor->font();
    font.setPointSizeF(font.pointSizeF() + 1);
    m_editor->setFont(font);
    m_editor->setTabStopDistance(QFontMetricsF(font).horizontalAdvance(u' ') * kTabWidthInSpaces);
    new MarkdownHighlighter(m_editor->document());
    connect(m_editor, &QPlainTextEdit::textChanged, this, &PageEditor::onTextChanged);
    layout->addWidget(m_editor, 1);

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
}

void PageEditor::openPage(const QString &slug)
{
    save();
    m_slug = slug;
    const bool isCurrentState = slug == NoteStore::kCurrentStateSlug;
    m_title->setText(isCurrentState ? m_notes.pageTitle(m_context, slug)
                                    : u"#"_s + m_notes.pageTitle(m_context, slug));
    m_clearDone->setVisible(isCurrentState);
    m_dirty = false;
    showText(QString());
    reloadFromDisk();
}

void PageEditor::reloadFromDisk()
{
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
        emit statusMessage(ok.error());
        return;
    }
    m_dirty = false;
    setSaveState(tr("Saved"));
}

void PageEditor::clearDoneItems()
{
    save();
    const Result<int> removed = m_notes.clearDoneItems(m_context);
    if (!removed) {
        QMessageBox::warning(this, tr("Clear done items"), removed.error());
        return;
    }
    emit statusMessage(*removed > 0 ? tr("Removed %n done item(s)", nullptr, *removed)
                                    : tr("No done items to remove"));
    reloadFromDisk();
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
}

void PageEditor::setSaveState(const QString &text)
{
    m_saveState->setText(text);
}

} // namespace familiar::ui
