#pragma once

#include <QIcon>

namespace familiar::ui {

// The app's icon (tray, windows), drawn in code so no image files are needed:
// a note card with a checklist, in the overlay's accent colour.
[[nodiscard]] QIcon appIcon();

} // namespace familiar::ui
