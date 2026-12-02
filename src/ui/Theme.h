#pragma once

#include <QColor>
#include <QString>

class QApplication;

// Familiar's look: one dark theme on every platform (a bundled Qt doesn't
// follow the desktop theme anyway), and the colours shared by its widgets.
namespace familiar::ui::theme {

inline constexpr char kText[] = "#e8e6e3";
inline constexpr char kMuted[] = "#9a9a9a";
inline constexpr char kAccent[] = "#f0c674";   // titles, headings
inline constexpr char kPositive[] = "#b5bd68"; // running, done, confirmations
inline constexpr char kInfo[] = "#81a2be";     // links, list bullets
inline constexpr char kTag[] = "#b294bb";
inline constexpr char kError[] = "#cc6666";
inline constexpr char kInactive[] = "#5a5a5a";

[[nodiscard]] QColor color(const char *hex);

// "color: <hex>;" for small stylesheet tweaks.
[[nodiscard]] QString textColor(const char *hex);

// Fusion style, the dark palette and the app icon.
void apply(QApplication &app);

} // namespace familiar::ui::theme
