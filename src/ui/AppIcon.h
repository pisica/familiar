#pragma once

#include <QIcon>
#include <QImage>
#include <QList>

namespace familiar::ui {

// The app's icon (tray, windows, the applications menu), built into the
// program from ui/icons/: the dragon's head at small sizes, where the whole
// dragon would be too small to make out, and the whole dragon at large sizes.
// The pictures are made from the artwork in art/ by art/make-icons.py.
[[nodiscard]] QIcon appIcon();

// Every size of the icon, smallest first, as images to save as files for
// places outside Familiar (the applications menu).
[[nodiscard]] QList<QImage> appIconImages();

} // namespace familiar::ui
