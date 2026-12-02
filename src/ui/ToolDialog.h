#pragma once

#include "core/Tool.h"

#include <QDialog>

class QCheckBox;
class QLabel;
class QLineEdit;
class QRadioButton;

namespace familiar::ui {

// Adds or edits a tool: a program (path, arguments, working folder) or a link.
class ToolDialog final : public QDialog {
    Q_OBJECT

public:
    explicit ToolDialog(const Tool &tool, QWidget *parent = nullptr);

    [[nodiscard]] Tool tool() const;

    void accept() override;

private:
    [[nodiscard]] QString validationProblem() const;
    void updateForKind();
    void browseForProgram();
    void browseForWorkingDirectory();

    Tool m_original;
    QLineEdit *m_name = nullptr;
    QRadioButton *m_program = nullptr;
    QRadioButton *m_link = nullptr;
    QWidget *m_programFields = nullptr;
    QWidget *m_linkFields = nullptr;
    QLineEdit *m_command = nullptr;
    QLineEdit *m_arguments = nullptr;
    QLineEdit *m_workingDirectory = nullptr;
    QLineEdit *m_url = nullptr;
    QCheckBox *m_startWithContext = nullptr;
    QCheckBox *m_stopOnQuit = nullptr;
    QLabel *m_error = nullptr;
};

} // namespace familiar::ui
