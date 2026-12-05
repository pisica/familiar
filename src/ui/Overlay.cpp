#include "ui/Overlay.h"

#include "ui/Theme.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QToolButton>
#include <QVBoxLayout>

#include <functional>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace familiar::ui {
namespace {

constexpr int kWidth = 320;
constexpr int kCornerRadius = 8;
constexpr auto kDefaultMessageDuration = 2500ms;
constexpr auto kTickFeedbackDelay = 350ms; // the tick stays visible before the item goes

// A label that reports left clicks (QLabel has no clicked signal).
class ClickableLabel final : public QLabel {
public:
    using QLabel::QLabel;
    std::function<void()> onClick;

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && onClick) {
            onClick();
            event->accept();
            return;
        }
        QLabel::mousePressEvent(event);
    }
};

QToolButton *headerButton(const QString &text, const QString &toolTip, QWidget *parent)
{
    auto *button = new QToolButton(parent);
    button->setText(text);
    button->setToolTip(toolTip);
    button->setFocusPolicy(Qt::NoFocus);
    return button;
}

void clearLayout(QLayout *layout)
{
    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *widget = item->widget())
            widget->deleteLater();
        delete item;
    }
}

QString overlayStyleSheet()
{
    return uR"(
        QLabel { color: %1; }
        QLabel#title { font-weight: 600; color: %2; }
        QLabel#footer, QLabel#empty { color: %3; }
        QLabel#empty { font-style: italic; }
        QToolButton { color: #cfcfcf; border: none; padding: 0 2px; font-size: 13pt; }
        QToolButton:hover { color: #ffffff; }
        QToolButton::menu-indicator { image: none; width: 0; }
    )"_s.arg(QLatin1StringView(theme::kText), QLatin1StringView(theme::kAccent),
             QLatin1StringView(theme::kMuted));
}

} // namespace

Overlay::Overlay(QWidget *parent)
    : QWidget(parent,
              Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
                  | Qt::WindowDoesNotAcceptFocus | Qt::X11BypassWindowManagerHint)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setFocusPolicy(Qt::NoFocus);
    setFixedWidth(kWidth);
    setStyleSheet(overlayStyleSheet());

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 8, 10, 10);
    root->setSpacing(6);

    auto *header = new QHBoxLayout;
    m_title = new QLabel(this);
    m_title->setObjectName(u"title"_s);
    auto *mainButton = headerButton(u"☰"_s, tr("Open main window"), this);
    connect(mainButton, &QToolButton::clicked, this, &Overlay::mainWindowRequested);
    m_menuButton = headerButton(u"⚙"_s, tr("Menu"), this);
    m_menuButton->setPopupMode(QToolButton::InstantPopup);
    header->addWidget(m_title, 1);
    header->addWidget(mainButton);
    header->addWidget(m_menuButton);
    root->addLayout(header);

    m_itemsLayout = new QVBoxLayout;
    m_itemsLayout->setSpacing(4);
    root->addLayout(m_itemsLayout);

    auto *footer = new ClickableLabel(this);
    footer->setObjectName(u"footer"_s);
    footer->setCursor(Qt::PointingHandCursor);
    footer->onClick = [this] { emit quickNoteRequested(); };
    m_footer = footer;
    root->addWidget(m_footer);

    m_messageTimer.setSingleShot(true);
    connect(&m_messageTimer, &QTimer::timeout, this, &Overlay::showFooterHint);

    setContextName({});
    setItems({});
    showFooterHint();
}

void Overlay::setContextName(const QString &name)
{
    m_context = name;
    m_title->setText(name.isEmpty() ? tr("No game selected") : name);
}

void Overlay::setItems(const QList<NowItem> &openItems)
{
    clearLayout(m_itemsLayout);
    if (openItems.isEmpty()) {
        auto *empty = new QLabel(tr("Nothing in the current state yet."), this);
        empty->setObjectName(u"empty"_s);
        m_itemsLayout->addWidget(empty);
    }
    for (const NowItem &item : openItems)
        m_itemsLayout->addWidget(createItemRow(item));
    adjustSize();
}

QWidget *Overlay::createItemRow(const NowItem &item)
{
    auto *row = new QWidget(this);
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);

    auto *box = new QCheckBox(row);
    box->setFocusPolicy(Qt::NoFocus);
    auto *label = new ClickableLabel(item.text, row);
    label->setWordWrap(true);
    label->onClick = [box] { box->setChecked(!box->isChecked()); };
    layout->addWidget(box, 0, Qt::AlignTop);
    layout->addWidget(label, 1);

    connect(box, &QCheckBox::toggled, this,
            [this, context = m_context, item, label, box](bool checked) {
                QFont font = label->font();
                font.setStrikeOut(checked);
                label->setFont(font);
                if (!checked)
                    return;
                // Unticking before the delay is up keeps the item.
                QTimer::singleShot(kTickFeedbackDelay, box, [this, context, item, box] {
                    if (!box->isChecked() || !box->isEnabled())
                        return; // unticked, or already sent by an earlier tick
                    box->setEnabled(false);
                    emit itemChecked(context, item);
                });
            });
    return row;
}

void Overlay::setMenu(QMenu *menu)
{
    m_menuButton->setMenu(menu);
}

void Overlay::setQuickNoteShortcut(const QString &shortcut)
{
    m_quickNoteShortcut = shortcut;
    if (!m_messageTimer.isActive())
        showFooterHint();
}

void Overlay::setBackgroundOpacity(double opacity)
{
    m_backgroundOpacity = opacity;
    update();
}

void Overlay::showMessage(const QString &message, std::chrono::milliseconds duration)
{
    m_footer->setText(message);
    m_footer->setStyleSheet(theme::textColor(theme::kPositive));
    m_messageTimer.start(duration);
}

void Overlay::showMessage(const QString &message)
{
    showMessage(message, kDefaultMessageDuration);
}

void Overlay::showFooterHint()
{
    m_footer->setStyleSheet({});
    m_footer->setText(m_quickNoteShortcut.isEmpty()
                          ? tr("+ Add note")
                          : tr("+ Add note  (%1)").arg(m_quickNoteShortcut));
}

void Overlay::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QColor(255, 255, 255, 40));
    p.setBrush(QColor(18, 18, 22, qRound(255 * m_backgroundOpacity)));
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), kCornerRadius, kCornerRadius);
}

void Overlay::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton)
        return;
    m_dragOffset = event->globalPosition().toPoint() - frameGeometry().topLeft();
    event->accept();
}

void Overlay::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragOffset)
        move(event->globalPosition().toPoint() - *m_dragOffset);
}

void Overlay::mouseReleaseEvent(QMouseEvent *event)
{
    if (!m_dragOffset || event->button() != Qt::LeftButton)
        return;
    m_dragOffset.reset();
    emit moved(pos());
}

} // namespace familiar::ui
