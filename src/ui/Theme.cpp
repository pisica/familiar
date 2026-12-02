#include "ui/Theme.h"

#include "ui/AppIcon.h"

#include <QApplication>
#include <QPalette>
#include <QStyleFactory>

using namespace Qt::StringLiterals;

namespace familiar::ui::theme {

QColor color(const char *hex)
{
    return QColor::fromString(QLatin1StringView(hex));
}

QString textColor(const char *hex)
{
    return u"color: %1;"_s.arg(QLatin1StringView(hex));
}

void apply(QApplication &app)
{
    QApplication::setStyle(QStyleFactory::create(u"Fusion"_s));

    const QColor text = color(kText);
    const QColor disabled(110, 110, 110);
    QPalette palette;
    palette.setColor(QPalette::Window, QColor(32, 33, 36));
    palette.setColor(QPalette::WindowText, text);
    palette.setColor(QPalette::Base, QColor(24, 25, 28));
    palette.setColor(QPalette::AlternateBase, QColor(38, 39, 43));
    palette.setColor(QPalette::Text, text);
    palette.setColor(QPalette::Button, QColor(45, 46, 50));
    palette.setColor(QPalette::ButtonText, text);
    palette.setColor(QPalette::Highlight, QColor(95, 129, 157));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    palette.setColor(QPalette::ToolTipBase, QColor(45, 46, 50));
    palette.setColor(QPalette::ToolTipText, text);
    palette.setColor(QPalette::PlaceholderText, QColor(130, 130, 130));
    palette.setColor(QPalette::Link, color(kInfo));
    for (const auto role : {QPalette::Text, QPalette::ButtonText, QPalette::WindowText})
        palette.setColor(QPalette::Disabled, role, disabled);
    QApplication::setPalette(palette);

    app.setWindowIcon(appIcon());
}

} // namespace familiar::ui::theme
