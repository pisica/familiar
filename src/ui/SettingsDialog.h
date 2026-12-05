#pragma once

#include "app/Settings.h"

#include <QDialog>
#include <QKeySequence>

#include <functional>
#include <map>

class QCheckBox;
class QKeySequenceEdit;
class QLabel;
class QSlider;

namespace familiar::ui {

// Hotkeys and overlay appearance.
class SettingsDialog final : public QDialog {
    Q_OBJECT

public:
    struct Values {
        std::map<HotkeyAction, QKeySequence> hotkeys;
        double overlayOpacity = 0.82;
        // Not saved: off each time Familiar starts.
        bool recordToolOutput = false;
        bool canRecordToolOutput = false; // shown greyed out when false
    };
    // Applies the values; returns problems to show (the dialog then stays open).
    using ApplyFunction = std::function<QStringList(const Values &)>;

    SettingsDialog(const Values &current, ApplyFunction apply, QWidget *parent = nullptr);

    [[nodiscard]] Values values() const;

    void accept() override;

signals:
    void overlayOpacityPreviewed(double opacity);

private:
    [[nodiscard]] QStringList duplicateHotkeys() const;

    ApplyFunction m_apply;
    std::map<HotkeyAction, QKeySequenceEdit *> m_hotkeyEdits;
    QSlider *m_opacity = nullptr;
    QCheckBox *m_recordToolOutput = nullptr;
    QLabel *m_opacityValue = nullptr;
    QLabel *m_error = nullptr;
};

} // namespace familiar::ui
