#pragma once

#include "core/NoteStore.h"

#include <QPoint>
#include <QSize>
#include <QTimer>
#include <QWidget>

#include <chrono>
#include <optional>

class QLabel;
class QMenu;
class QScrollArea;
class QToolButton;
class QVBoxLayout;

namespace familiar::ui {

// The small always-visible panel with the current state of the selected game.
// Drag it to move it; drag its right or bottom edge, or the grip in its
// bottom-right corner, to resize it. Items wrap to its width, and scroll when
// they don't fit its height.
//
// It never takes keyboard focus: ticking an item or dragging the panel leaves
// focus with the game. On X11 it is an override-redirect window, which stays
// above every managed window, including a focused borderless game.
class Overlay final : public QWidget {
    Q_OBJECT

public:
    explicit Overlay(QWidget *parent = nullptr);

    static constexpr QSize kDefaultSize{320, 240};
    static constexpr QSize kMinimumSize{200, 110};

    void setContextName(const QString &name); // empty: no game selected
    void setItems(const QList<NowItem> &openItems);
    void setMenu(QMenu *menu);
    void setQuickNoteShortcut(const QString &shortcut); // shown in the footer hint
    void setBackgroundOpacity(double opacity);

    // Shows `message` in the footer for a while, then the hint again.
    void showMessage(const QString &message, std::chrono::milliseconds duration);
    void showMessage(const QString &message);

signals:
    // `context` is the game the item was shown for, even if another game has
    // been selected since (ticks are reported after a short visual delay).
    void itemChecked(const QString &context, const familiar::NowItem &item);
    void quickNoteRequested();
    void mainWindowRequested();
    void moved(const QPoint &topLeft);
    // After the user resized it (not on every step of the drag).
    void resized(const QSize &size);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    QWidget *createItemRow(const NowItem &item);
    void showFooterHint();

    QString m_context;
    QLabel *m_title = nullptr;
    QToolButton *m_menuButton = nullptr;
    QScrollArea *m_scroll = nullptr;
    QVBoxLayout *m_itemsLayout = nullptr;
    QList<QWidget *> m_resizeHandles;
    QLabel *m_footer = nullptr;
    QTimer m_messageTimer;
    QString m_quickNoteShortcut;
    double m_backgroundOpacity = 0.82;
    std::optional<QPoint> m_dragOffset;
};

} // namespace familiar::ui
