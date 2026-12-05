#include "ui/CurrentStateView.h"

#include "app/Logging.h"
#include "core/NoteSyntax.h"
#include "ui/Theme.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>

using namespace Qt::StringLiterals;

namespace familiar::ui {
namespace {

constexpr int kMatchAlpha = 60; // search highlight: the accent colour, faint

// An item's text: looks like plain text until clicked, then edits in place.
class ItemEdit final : public QLineEdit {
public:
    using QLineEdit::QLineEdit;

    std::function<void()> onEscape;
    std::function<void()> onFocusLost;

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Escape && onEscape) {
            onEscape();
            return;
        }
        QLineEdit::keyPressEvent(event);
    }

    void focusOutEvent(QFocusEvent *event) override
    {
        QLineEdit::focusOutEvent(event); // emits editingFinished first
        if (onFocusLost)
            onFocusLost();
    }
};

} // namespace

// One item: checkbox, editable text, and a ✕ that shows on hover.
class ItemRow final : public QWidget {
public:
    std::function<void(const NowItem &, bool)> onToggled;
    std::function<void(const NowItem &, const QString &)> onTextEdited;
    std::function<void(const NowItem &)> onDeleteRequested;
    std::function<void()> onEditEnded;

    explicit ItemRow(const NowItem &item, QWidget *parent) : QWidget(parent), m_item(item)
    {
        auto *layout = new QHBoxLayout(this);
        layout->setContentsMargins(4, 1, 4, 1);
        layout->setSpacing(6);

        m_box = new QCheckBox(this);
        m_box->setToolTip(tr("Tick or untick"));
        connect(m_box, &QCheckBox::toggled, this, [this](bool checked) {
            if (onToggled)
                onToggled(m_item, checked);
        });

        m_edit = new ItemEdit(this);
        m_edit->setFrame(false);
        m_edit->setStyleSheet(u"QLineEdit { background: transparent; }"
                              u"QLineEdit:focus { background: palette(base); }"_s);
        m_edit->setToolTip(tr("Click to edit"));
        connect(m_edit, &QLineEdit::editingFinished, this, [this] {
            if (!m_edit->isModified())
                return;
            m_edit->setModified(false);
            m_edit->clearFocus(); // Enter ends the edit too
            if (onTextEdited)
                onTextEdited(m_item, m_edit->text());
        });
        m_edit->onEscape = [this] {
            m_edit->setText(m_item.text); // also clears isModified()
            m_edit->clearFocus();
        };
        m_edit->onFocusLost = [this] {
            if (onEditEnded)
                onEditEnded();
        };

        m_delete = new QToolButton(this);
        m_delete->setText(u"✕"_s);
        m_delete->setToolTip(tr("Delete item"));
        m_delete->setAutoRaise(true);
        m_delete->setFocusPolicy(Qt::NoFocus);
        QSizePolicy keepSpace = m_delete->sizePolicy();
        keepSpace.setRetainSizeWhenHidden(true);
        m_delete->setSizePolicy(keepSpace);
        m_delete->hide();
        connect(m_delete, &QToolButton::clicked, this, [this] {
            if (onDeleteRequested)
                onDeleteRequested(m_item);
        });

        layout->addWidget(m_box);
        layout->addWidget(m_edit, 1);
        layout->addWidget(m_delete);
        showItem();
    }

    [[nodiscard]] const NowItem &item() const { return m_item; }
    [[nodiscard]] QString text() const { return m_edit->text(); }
    [[nodiscard]] bool isEditing() const { return m_edit->hasFocus(); }

    // Shows `item` as read from disk again. Text being edited is kept, and
    // so is the item it belongs to, unless the item is the same one.
    void setItem(const NowItem &item)
    {
        if (isEditing() && item.text != m_item.text)
            return; // saving the edit will report that the item changed
        m_item = item;
        showItem();
    }

    void setHighlighted(bool highlighted)
    {
        setAutoFillBackground(highlighted);
        if (highlighted) {
            QPalette p = palette();
            QColor tint = theme::color(theme::kAccent);
            tint.setAlpha(kMatchAlpha);
            p.setColor(QPalette::Window, tint);
            setPalette(p);
        }
    }

protected:
    void enterEvent(QEnterEvent *event) override
    {
        m_delete->show();
        QWidget::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override
    {
        m_delete->hide();
        QWidget::leaveEvent(event);
    }

private:
    void showItem()
    {
        {
            const QSignalBlocker blocker(m_box);
            m_box->setChecked(m_item.done);
        }
        if (!isEditing() && m_edit->text() != m_item.text) {
            m_edit->setText(m_item.text);
            m_edit->setCursorPosition(0);
        }
        QFont font = m_edit->font();
        font.setStrikeOut(m_item.done);
        m_edit->setFont(font);
        QPalette p = m_edit->palette();
        p.setColor(QPalette::Text, theme::color(m_item.done ? theme::kMuted : theme::kText));
        m_edit->setPalette(p);
    }

    NowItem m_item;
    QCheckBox *m_box = nullptr;
    ItemEdit *m_edit = nullptr;
    QToolButton *m_delete = nullptr;
};

CurrentStateView::CurrentStateView(NoteStore &notes, QWidget *parent)
    : QWidget(parent),
      m_notes(notes)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    m_notice = new QLabel(this);
    m_notice->setWordWrap(true);
    m_notice->setStyleSheet(theme::textColor(theme::kMuted));
    m_notice->hide();
    layout->addWidget(m_notice);

    auto *rows = new QWidget;
    m_rowsLayout = new QVBoxLayout(rows);
    m_rowsLayout->setContentsMargins(0, 4, 0, 4);
    m_rowsLayout->setSpacing(0);
    m_empty = new QLabel(tr("No items yet. Add one below, or with a quick note."), rows);
    m_empty->setStyleSheet(theme::textColor(theme::kMuted));
    m_empty->setContentsMargins(4, 4, 4, 4);
    m_rowsLayout->addWidget(m_empty);
    m_rowsLayout->addStretch(1);

    m_scroll = new QScrollArea(this);
    m_scroll->setWidget(rows);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    layout->addWidget(m_scroll, 1);

    m_add = new QLineEdit(this);
    m_add->setPlaceholderText(tr("Add an item and press Enter"));
    m_add->setClearButtonEnabled(true);
    connect(m_add, &QLineEdit::returnPressed, this, &CurrentStateView::addItem);
    layout->addWidget(m_add);
}

void CurrentStateView::setContext(const QString &context)
{
    m_context = context;
    m_reloadPending = false;
    m_add->clear();
    m_add->setEnabled(!context.isEmpty());
    m_items = context.isEmpty() ? QList<NowItem>() : m_notes.currentState(context);
    rebuildRows();
}

void CurrentStateView::reload()
{
    if (m_context.isEmpty())
        return;
    const QList<NowItem> items = m_notes.currentState(m_context);
    updateNotice();

    if (items.size() == m_rows.size()) {
        // Same items, maybe ticked or worded differently: update in place, so
        // a click in progress or the text being edited isn't lost.
        m_items = items;
        for (qsizetype i = 0; i < items.size(); ++i)
            m_rows[i]->setItem(items[i]);
        highlightSearch(false);
        return;
    }
    if (isEditing()) {
        m_reloadPending = true;
        return;
    }
    m_items = items;
    rebuildRows();
}

void CurrentStateView::setSearchText(const QString &text)
{
    if (text == m_search)
        return;
    m_search = text;
    highlightSearch(true);
}

void CurrentStateView::rebuildRows()
{
    m_reloadPending = false;
    for (ItemRow *row : std::as_const(m_rows)) {
        m_rowsLayout->removeWidget(row);
        row->hide();
        row->deleteLater(); // may be in the middle of reporting a click
    }
    m_rows.clear();

    const qsizetype firstRow = m_rowsLayout->indexOf(m_empty) + 1;
    for (const NowItem &item : std::as_const(m_items)) {
        auto *row = new ItemRow(item, m_scroll->widget());
        row->onToggled = [this](const NowItem &changed, bool done) {
            apply(m_notes.setItemDone(m_context, changed, done));
        };
        row->onTextEdited = [this](const NowItem &changed, const QString &text) {
            apply(m_notes.setItemText(m_context, changed, text));
        };
        row->onDeleteRequested = [this](const NowItem &removed) {
            apply(m_notes.deleteItem(m_context, removed));
        };
        row->onEditEnded = [this] { editEnded(); };
        m_rowsLayout->insertWidget(int(firstRow + m_rows.size()), row);
        m_rows << row;
    }
    m_empty->setVisible(m_rows.isEmpty() && !m_context.isEmpty());
    updateNotice();
    highlightSearch(false);
}

void CurrentStateView::updateNotice()
{
    const int unreadable = m_context.isEmpty() ? 0 : m_notes.unreadableLineCount(m_context);
    m_notice->setText(tr("Lines that aren't checklist items: %1. They're kept in the file, "
                         "but not shown here.")
                          .arg(unreadable));
    m_notice->setVisible(unreadable > 0);
}

void CurrentStateView::apply(const Result<> &result)
{
    if (!result)
        qCWarning(lcUi).noquote() << result.error();
        emit statusMessage(result.error());
    reload();
}

void CurrentStateView::addItem()
{
    if (m_add->text().trimmed().isEmpty())
        return;
    const Result<> added = m_notes.addItem(m_context, m_add->text());
    if (added)
        m_add->clear();
    apply(added);
    if (added && !m_rows.isEmpty()) {
        ItemRow *last = m_rows.last();
        QTimer::singleShot(0, this, [this, last] {
            if (m_rows.contains(last))
                m_scroll->ensureWidgetVisible(last);
        });
    }
}

void CurrentStateView::editEnded()
{
    if (m_reloadPending)
        reload();
}

void CurrentStateView::highlightSearch(bool scrollToFirst)
{
    const QRegularExpression pattern = syntax::searchPattern(m_search);
    ItemRow *first = nullptr;
    for (ItemRow *row : std::as_const(m_rows)) {
        const bool match = !m_search.isEmpty() && pattern.match(row->text()).hasMatch();
        row->setHighlighted(match);
        if (match && !first)
            first = row;
    }
    if (scrollToFirst && first)
        m_scroll->ensureWidgetVisible(first);
}

bool CurrentStateView::isEditing() const
{
    return std::any_of(m_rows.cbegin(), m_rows.cend(),
                       [](const ItemRow *row) { return row->isEditing(); });
}

} // namespace familiar::ui
