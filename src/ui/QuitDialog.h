#pragma once

#include "app/ToolRunner.h"

#include <QDialog>
#include <QList>

class QCheckBox;

namespace familiar::ui {

// Shown when quitting while tools marked "Stop when Familiar quits" are running:
// lists them, and lets the user keep some or all of them running this time.
class QuitDialog final : public QDialog {
    Q_OBJECT

public:
    // `closing`: tools that would stop with Familiar. `staying`: other running
    // tools, which keep running anyway (listed for information).
    QuitDialog(const QList<RunningTool> &closing, const QList<RunningTool> &staying,
               QWidget *parent = nullptr);

    // The tools to stop: `closing` minus the ones the user chose to keep.
    [[nodiscard]] QList<RunningTool> toolsToStop() const;

private:
    void syncKeepAll();

    QList<RunningTool> m_closing;
    QList<QCheckBox *> m_keepBoxes; // parallel to m_closing
    QCheckBox *m_keepAll = nullptr;
};

} // namespace familiar::ui
