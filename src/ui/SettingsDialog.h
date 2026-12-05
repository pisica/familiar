#pragma once

#include "app/Settings.h"

#include <QDialog>
#include <QKeySequence>

#include <functional>
#include <map>

class QCheckBox;
class QKeySequenceEdit;
class QLabel;
class QPushButton;
class QSlider;

namespace familiar::ui {

// Hotkeys, overlay appearance, tool output, the notes folder and the
// applications-menu entry. Moving the notes and the menu entry happen at
// once, not on OK.
class SettingsDialog final : public QDialog {
    Q_OBJECT

public:
    struct Values {
        std::map<HotkeyAction, QKeySequence> hotkeys;
        double overlayOpacity = 0.82;
        // Not saved: off each time Familiar starts.
        bool recordToolOutput = false;
        bool canRecordToolOutput = false; // shown greyed out when false
        QString dataFolder;
        bool dataFolderFixed = false; // given on start: can't be moved here
    };
    // Applies the values; returns problems to show (the dialog then stays open).
    using ApplyFunction = std::function<QStringList(const Values &)>;

    SettingsDialog(const Values &current, ApplyFunction apply, QWidget *parent = nullptr);

    [[nodiscard]] Values values() const;

    void accept() override;

signals:
    void overlayOpacityPreviewed(double opacity);
    // "Move…" for the notes folder: handled at once, not on OK.
    void moveDataFolderRequested();

private:
    [[nodiscard]] QStringList duplicateHotkeys() const;
    void showMenuEntryState();
    void showProblem(const QString &problem);

    ApplyFunction m_apply;
    std::map<HotkeyAction, QKeySequenceEdit *> m_hotkeyEdits;
    QSlider *m_opacity = nullptr;
    QCheckBox *m_recordToolOutput = nullptr;
    QLabel *m_opacityValue = nullptr;
    QLabel *m_menuEntryState = nullptr;
    QPushButton *m_addMenuEntry = nullptr;
    QPushButton *m_removeMenuEntry = nullptr;
    QLabel *m_error = nullptr;
};

} // namespace familiar::ui
