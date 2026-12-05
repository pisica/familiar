#include "ui/Overlay.h"

#include "ui/Theme.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QToolButton>
#include <QVBoxLayout>

#include <functional>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace familiar::ui {
namespace {

constexpr int kCornerRadius = 8;
constexpr int kEdgeGrip = 5;    // width of the strips along the right and bottom edges
constexpr int kCornerGrip = 14; // size of the bottom-right corner grip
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

// A one-line label that ends in "…" when its text doesn't fit, with the
// whole text as its tooltip.
class ElidedLabel final : public QLabel {
public:
    using QLabel::QLabel;

    void setFullText(const QString &text)
    {
        m_fullText = text;
        setToolTip(text);
        elide();
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QLabel::resizeEvent(event);
        elide();
    }

private:
    void elide() { setText(fontMetrics().elidedText(m_fullText, Qt::ElideRight, width())); }

    QString m_fullText;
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
        if (QWidget *widget = item->widget()) {
            widget->hide(); // until it goes, it would show where it was
            widget->deleteLater();
        }
        delete item;
    }
}

// An invisible strip along an edge of the overlay (or its corner) that
// resizes it when dragged. The overlay bypasses the window manager, so it
// can't offer this itself.
class ResizeHandle final : public QWidget {
public:
    std::function<void()> onFinished;

    ResizeHandle(Qt::Edges edges, QWidget *window) : QWidget(window), m_edges(edges)
    {
        const bool corner = edges == (Qt::RightEdge | Qt::BottomEdge);
        setCursor(corner                        ? Qt::SizeFDiagCursor
                  : edges & Qt::RightEdge ? Qt::SizeHorCursor
                                                : Qt::SizeVerCursor);
        setToolTip(corner ? tr("Drag to resize") : QString());
    }

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton)
            return;
        m_start = event->globalPosition().toPoint();
        m_startSize = window()->size();
        m_dragging = true;
        event->accept();
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (!m_dragging)
            return;
        const QPoint delta = event->globalPosition().toPoint() - m_start;
        QSize size = m_startSize;
        if (m_edges & Qt::RightEdge)
            size.rwidth() += delta.x();
        if (m_edges & Qt::BottomEdge)
            size.rheight() += delta.y();
        if (const QScreen *screen = window()->screen())
            size = size.boundedTo(screen->availableGeometry().size());
        window()->resize(size.expandedTo(window()->minimumSize()));
        event->accept();
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (!m_dragging || event->button() != Qt::LeftButton)
            return;
        m_dragging = false;
        if (onFinished)
            onFinished();
        event->accept();
    }

    void paintEvent(QPaintEvent *) override
    {
        if (m_edges != (Qt::RightEdge | Qt::BottomEdge))
            return;
        // Three short diagonal lines, faint, so the corner reads as a grip.
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor(255, 255, 255, underMouse() || m_dragging ? 140 : 60), 1.2));
        const QPointF end(width() - 3.5, height() - 3.5);
        for (const double length : {4.0, 7.5, 11.0})
            p.drawLine(end - QPointF(length, 0), end - QPointF(0, length));
    }

    void enterEvent(QEnterEvent *event) override
    {
        update();
        QWidget::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override
    {
        update();
        QWidget::leaveEvent(event);
    }

private:
    Qt::Edges m_edges;
    QPoint m_start;
    QSize m_startSize;
    bool m_dragging = false;
};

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
        QScrollArea, QScrollArea > QWidget > QWidget { background: transparent; }
        QScrollBar:vertical { background: transparent; width: 6px; margin: 0; }
        QScrollBar::handle:vertical {
            background: rgba(255, 255, 255, 70); border-radius: 3px; min-height: 24px;
        }
        QScrollBar::handle:vertical:hover { background: rgba(255, 255, 255, 130); }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
        QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: none; }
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
    setMinimumSize(kMinimumSize);
    resize(kDefaultSize);
    setStyleSheet(overlayStyleSheet());

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 8, 10, 10);
    root->setSpacing(6);

    auto *header = new QHBoxLayout;
    auto *title = new ElidedLabel(this);
    title->setObjectName(u"title"_s);
    title->setMinimumWidth(0);
    title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_title = title;
    auto *mainButton = headerButton(u"☰"_s, tr("Open main window"), this);
    connect(mainButton, &QToolButton::clicked, this, &Overlay::mainWindowRequested);
    m_menuButton = headerButton(u"⚙"_s, tr("Menu"), this);
    m_menuButton->setPopupMode(QToolButton::InstantPopup);
    header->addWidget(m_title, 1);
    header->addWidget(mainButton);
    header->addWidget(m_menuButton);
    root->addLayout(header);

    // Items wrap to the overlay's width and scroll when they don't fit.
    auto *items = new QWidget;
    m_itemsLayout = new QVBoxLayout(items);
    m_itemsLayout->setContentsMargins(0, 0, 4, 0); // room before the scroll bar
    m_itemsLayout->setSpacing(4);
    m_scroll = new QScrollArea(this);
    m_scroll->setWidget(items);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setFocusPolicy(Qt::NoFocus);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->verticalScrollBar()->setFocusPolicy(Qt::NoFocus);
    root->addWidget(m_scroll, 1);

    auto *footer = new ClickableLabel(this);
    footer->setObjectName(u"footer"_s);
    footer->setCursor(Qt::PointingHandCursor);
    footer->onClick = [this] { emit quickNoteRequested(); };
    m_footer = footer;
    root->addWidget(m_footer);

    for (const Qt::Edges edges : {Qt::Edges(Qt::RightEdge), Qt::Edges(Qt::BottomEdge),
                                  Qt::RightEdge | Qt::BottomEdge}) {
        auto *handle = new ResizeHandle(edges, this);
        handle->onFinished = [this] { emit resized(size()); };
        m_resizeHandles << handle;
    }

    m_messageTimer.setSingleShot(true);
    connect(&m_messageTimer, &QTimer::timeout, this, &Overlay::showFooterHint);

    setContextName({});
    setItems({});
    showFooterHint();
}

void Overlay::setContextName(const QString &name)
{
    m_context = name;
    static_cast<ElidedLabel *>(m_title)->setFullText(name.isEmpty() ? tr("No game selected")
                                                                    : name);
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
    m_itemsLayout->addStretch(1); // items start at the top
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

void Overlay::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    const int w = width();
    const int h = height();
    m_resizeHandles[0]->setGeometry(w - kEdgeGrip, kCornerRadius, kEdgeGrip,
                                    h - kCornerRadius - kCornerGrip);
    m_resizeHandles[1]->setGeometry(kCornerRadius, h - kEdgeGrip, w - kCornerRadius - kCornerGrip,
                                    kEdgeGrip);
    m_resizeHandles[2]->setGeometry(w - kCornerGrip, h - kCornerGrip, kCornerGrip, kCornerGrip);
    for (QWidget *handle : std::as_const(m_resizeHandles))
        handle->raise();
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
