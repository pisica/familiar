#include "ui/AppIcon.h"

#include "ui/Theme.h"

#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

namespace familiar::ui {
namespace {

// Drawn on a 64x64 grid, scaled to `size`.
QPixmap render(int size)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(size / 64.0, size / 64.0);

    // Card
    p.setPen(Qt::NoPen);
    p.setBrush(theme::color(theme::kAccent));
    p.drawRoundedRect(QRectF(6, 4, 52, 56), 9, 9);

    // Checklist: one ticked row, two open rows
    p.setPen(QPen(QColor(29, 31, 33), 4.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    QPainterPath tick;
    tick.moveTo(14, 18);
    tick.lineTo(18, 22);
    tick.lineTo(25, 13);
    p.drawPath(tick);
    p.drawLine(QPointF(31, 18), QPointF(49, 18));
    for (const qreal y : {33.0, 47.0}) {
        p.drawRoundedRect(QRectF(14, y - 4.5, 9, 9), 2, 2);
        p.drawLine(QPointF(31, y), QPointF(49, y));
    }
    return pixmap;
}

} // namespace

QIcon appIcon()
{
    static const QIcon icon = [] {
        QIcon i;
        for (const int size : {16, 22, 24, 32, 48, 64, 128, 256})
            i.addPixmap(render(size));
        return i;
    }();
    return icon;
}

QImage appIconImage(int size)
{
    return render(size).toImage();
}

} // namespace familiar::ui
