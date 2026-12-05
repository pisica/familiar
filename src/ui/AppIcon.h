#pragma once

#include <QIcon>
#include <QImage>

namespace familiar::ui {

// The app's icon (tray, windows), drawn in code so no image files are needed:
// a note card with a checklist, in the overlay's accent colour.
[[nodiscard]] QIcon appIcon();

// The same icon as an image file's content, for places outside Familiar
// (the applications menu).
[[nodiscard]] QImage appIconImage(int size = 256);

} // namespace familiar::ui
