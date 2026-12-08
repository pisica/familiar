#include "ui/AppIcon.h"

#include <QString>

using namespace Qt::StringLiterals;

namespace familiar::ui {
namespace {

// The same sizes as FAMILIAR_ICON_SIZES in src/CMakeLists.txt.
constexpr int kSizes[] = {16, 22, 24, 32, 48, 64, 128, 256, 512};

QString resource(int size)
{
    return u":/icons/familiar-%1.png"_s.arg(size);
}

} // namespace

QIcon appIcon()
{
    static const QIcon icon = [] {
        QIcon i;
        for (const int size : kSizes)
            i.addFile(resource(size), QSize(size, size));
        return i;
    }();
    return icon;
}

QList<QImage> appIconImages()
{
    QList<QImage> images;
    for (const int size : kSizes)
        images.append(QImage(resource(size)));
    return images;
}

} // namespace familiar::ui
