#include "ui/QuickNoteBar.h"

#include "core/NoteSyntax.h"
#include "ui/Theme.h"

#include <QAbstractItemView>
#include <QCompleter>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QScreen>
#include <QStringListModel>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace familiar::ui {
namespace {

constexpr int kWidth = 420;
constexpr int kAnchorGap = 6;
constexpr int kCompletionPopupWidth = 220;

QString quickNoteBarStyleSheet()
{
    return uR"(
        QLabel { color: %1; }
        QLineEdit {
            color: #f0f0f0; background: rgba(255, 255, 255, 18);
            border: 1px solid rgba(240, 198, 116, 140); border-radius: 4px;
            padding: 5px 6px; font-size: 11pt;
            selection-background-color: #5f819d;
        }
    )"_s.arg(QLatin1StringView(theme::kMuted));
}

} // namespace

QuickNoteBar::QuickNoteBar(QWidget *parent)
    : QWidget(parent, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedWidth(kWidth);
    setStyleSheet(quickNoteBarStyleSheet());

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 8, 10, 10);
    layout->setSpacing(5);
    m_hint = new QLabel(this);
    m_edit = new QLineEdit(this);
    m_edit->setPlaceholderText(tr("Note for the current state, or #tag to add it to a page"));
    layout->addWidget(m_hint);
    layout->addWidget(m_edit);

    m_tagModel = new QStringListModel(this);
    m_completer = new QCompleter(m_tagModel, this);
    m_completer->setCaseSensitivity(Qt::CaseInsensitive);
    m_completer->setCompletionMode(QCompleter::PopupCompletion);
    m_completer->setWidget(m_edit);
    connect(m_completer, qOverload<const QString &>(&QCompleter::activated), this,
            &QuickNoteBar::insertCompletion);

    connect(m_edit, &QLineEdit::textEdited, this, [this] {
        updateDestinationHint();
        updateCompletion();
    });
    connect(m_edit, &QLineEdit::returnPressed, this, [this] {
        // Enter in the completion popup picks a tag; it doesn't submit.
        if (!m_completer->popup()->isVisible())
            finish(Outcome::Submit);
    });

    updateDestinationHint();
}

void QuickNoteBar::setContextName(const QString &name)
{
    m_context = name;
    updateDestinationHint();
}

void QuickNoteBar::setPageTitles(const QStringList &titles)
{
    m_tagModel->setStringList(titles);
    m_existingSlugs.clear();
    for (const QString &title : titles)
        m_existingSlugs.insert(syntax::slugForTag(title));
    updateDestinationHint();
}

void QuickNoteBar::popup(const QRect &anchor)
{
    m_finishing = false;
    adjustSize();

    QScreen *screen = anchor.isEmpty() ? nullptr : QGuiApplication::screenAt(anchor.center());
    if (!screen)
        screen = QGuiApplication::primaryScreen();
    const QRect available = screen->availableGeometry();

    QPoint position;
    if (anchor.isEmpty()) {
        position = {available.center().x() - width() / 2, available.top() + available.height() / 5};
    } else {
        position = {anchor.right() - width() + 1, anchor.bottom() + kAnchorGap};
        if (position.y() + height() > available.bottom())
            position.setY(anchor.top() - height() - kAnchorGap);
    }
    position.setX(qBound(available.left(), position.x(), available.right() - width()));
    position.setY(qBound(available.top(), position.y(), available.bottom() - height()));
    move(position);

    show();
    raise();
    activateWindow();
    m_edit->setFocus();
}

void QuickNoteBar::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        finish(Outcome::Cancel);
        return;
    }
    QWidget::keyPressEvent(event);
}

void QuickNoteBar::changeEvent(QEvent *event)
{
    // Clicking back into the game closes the bar; the typed text is kept for next time.
    if (event->type() == QEvent::ActivationChange && isVisible() && !isActiveWindow()
        && !m_finishing)
        finish(Outcome::FocusLost);
    QWidget::changeEvent(event);
}

void QuickNoteBar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QColor(255, 255, 255, 50));
    p.setBrush(QColor(18, 18, 22, 235));
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);
}

void QuickNoteBar::finish(Outcome outcome)
{
    m_finishing = true;
    hide();
    switch (outcome) {
    case Outcome::Submit: {
        const QString text = m_edit->text();
        if (text.trimmed().isEmpty()) {
            emit cancelled();
            return;
        }
        m_edit->clear();
        updateDestinationHint();
        emit submitted(text);
        return;
    }
    case Outcome::Cancel:
        emit cancelled();
        return;
    case Outcome::FocusLost:
        emit focusLost();
        return;
    }
}

void QuickNoteBar::updateDestinationHint()
{
    const syntax::ParsedNote note = syntax::parseNote(m_edit->text());
    QString destination;
    if (note.tags.isEmpty()) {
        destination = tr("current state");
    } else {
        QStringList pages;
        for (const QString &tag : note.tags) {
            pages << (m_existingSlugs.contains(syntax::slugForTag(tag)) ? u"#"_s + tag
                                                                        : tr("#%1 (new)").arg(tag));
        }
        destination = pages.join(u", "_s);
    }
    const QString game = m_context.isEmpty() ? tr("No game selected") : m_context;
    m_hint->setText(u"%1  →  %2"_s.arg(game, destination));
}

qsizetype QuickNoteBar::wordStartAtCursor() const
{
    const QString text = m_edit->text();
    qsizetype start = m_edit->cursorPosition();
    while (start > 0 && !text[start - 1].isSpace())
        --start;
    return start;
}

QString QuickNoteBar::tagPrefixAtCursor() const
{
    const qsizetype start = wordStartAtCursor();
    const QString word = m_edit->text().mid(start, m_edit->cursorPosition() - start);
    return word.startsWith(u'#') ? word.mid(1) : QString();
}

void QuickNoteBar::updateCompletion()
{
    const QString prefix = tagPrefixAtCursor();
    if (prefix.isEmpty()) {
        m_completer->popup()->hide();
        return;
    }
    m_completer->setCompletionPrefix(prefix);
    if (m_completer->completionCount() == 0) {
        m_completer->popup()->hide();
        return;
    }
    m_completer->popup()->setCurrentIndex(m_completer->completionModel()->index(0, 0));
    m_completer->complete(QRect(0, 0, kCompletionPopupWidth, m_edit->height()));
}

void QuickNoteBar::insertCompletion(const QString &completion)
{
    const qsizetype wordStart = wordStartAtCursor();
    const QString replacement = u"#"_s + completion + u' ';
    QString text = m_edit->text();
    text.replace(wordStart, m_edit->cursorPosition() - wordStart, replacement);
    m_edit->setText(text);
    m_edit->setCursorPosition(int(wordStart + replacement.size()));
    updateDestinationHint();
}

} // namespace familiar::ui
