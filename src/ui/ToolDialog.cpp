#include "ui/ToolDialog.h"

#include "ui/Theme.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace familiar::ui {
namespace {

constexpr int kMinimumWidth = 520;

QWidget *withBrowseButton(QLineEdit *edit, QWidget *parent, const QObject *context,
                          std::function<void()> browse)
{
    auto *row = new QWidget(parent);
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(edit, 1);
    auto *button = new QPushButton(ToolDialog::tr("Browse…"), row);
    QObject::connect(button, &QPushButton::clicked, context, std::move(browse));
    layout->addWidget(button);
    return row;
}

// Where file dialogs open: next to the current value, else the home folder.
QString browseStartDir(const QString &current)
{
    const QString path = expandHome(current.trimmed());
    if (path.isEmpty())
        return QDir::homePath();
    const QFileInfo file(path);
    return file.isDir() ? file.absoluteFilePath() : file.absolutePath();
}

} // namespace

ToolDialog::ToolDialog(const Tool &tool, QWidget *parent) : QDialog(parent), m_original(tool)
{
    setWindowTitle(tool.id.isEmpty() ? tr("Add tool") : tr("Edit tool"));
    setMinimumWidth(kMinimumWidth);

    auto *layout = new QVBoxLayout(this);
    auto *form = new QFormLayout;
    layout->addLayout(form);

    m_name = new QLineEdit(tool.name, this);
    m_name->setPlaceholderText(tr("e.g. Path of Building"));
    form->addRow(tr("Name"), m_name);

    auto *kindRow = new QWidget(this);
    auto *kindLayout = new QHBoxLayout(kindRow);
    kindLayout->setContentsMargins(0, 0, 0, 0);
    m_program = new QRadioButton(tr("Program"), kindRow);
    m_link = new QRadioButton(tr("Link"), kindRow);
    kindLayout->addWidget(m_program);
    kindLayout->addWidget(m_link);
    kindLayout->addStretch();
    form->addRow(tr("Type"), kindRow);

    m_programFields = new QWidget(this);
    auto *programForm = new QFormLayout(m_programFields);
    programForm->setContentsMargins(0, 0, 0, 0);
    m_command = new QLineEdit(tool.command, this);
    m_command->setPlaceholderText(tr("Executable, AppImage or script"));
    programForm->addRow(tr("Program"),
                        withBrowseButton(m_command, this, this, [this] { browseForProgram(); }));
    m_arguments = new QLineEdit(tool.arguments, this);
    m_arguments->setPlaceholderText(tr("Optional, e.g. --ozone-platform=x11"));
    programForm->addRow(tr("Arguments"), m_arguments);
    m_workingDirectory = new QLineEdit(tool.workingDirectory, this);
    m_workingDirectory->setPlaceholderText(tr("Optional; default is the program's folder"));
    programForm->addRow(tr("Run in"), withBrowseButton(m_workingDirectory, this, this, [this] {
                            browseForWorkingDirectory();
                        }));
    form->addRow(m_programFields);

    m_linkFields = new QWidget(this);
    auto *linkForm = new QFormLayout(m_linkFields);
    linkForm->setContentsMargins(0, 0, 0, 0);
    m_url = new QLineEdit(tool.url, this);
    m_url->setPlaceholderText(tr("e.g. https://poe2db.tw"));
    linkForm->addRow(tr("Link"), m_url);
    form->addRow(m_linkFields);

    m_startWithContext = new QCheckBox(this);
    m_startWithContext->setChecked(tool.startWithContext);
    m_stopOnQuit = new QCheckBox(tr("Stop when Familiar quits"), this);
    m_stopOnQuit->setChecked(tool.stopOnQuit);
    layout->addWidget(m_startWithContext);
    layout->addWidget(m_stopOnQuit);

    m_error = new QLabel(this);
    m_error->setStyleSheet(theme::textColor(theme::kError));
    m_error->setWordWrap(true);
    m_error->hide();
    layout->addWidget(m_error);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &ToolDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &ToolDialog::reject);
    layout->addWidget(buttons);

    (tool.isLink() ? m_link : m_program)->setChecked(true);
    connect(m_program, &QRadioButton::toggled, this, &ToolDialog::updateForKind);
    updateForKind();
}

void ToolDialog::updateForKind()
{
    const bool program = m_program->isChecked();
    m_programFields->setVisible(program);
    m_linkFields->setVisible(!program);
    m_stopOnQuit->setVisible(program);
    m_startWithContext->setText(program ? tr("Start when this game is selected")
                                        : tr("Open when this game is selected"));
    adjustSize();
}

void ToolDialog::browseForProgram()
{
    const QString file = QFileDialog::getOpenFileName(this, tr("Choose program"),
                                                      browseStartDir(m_command->text()));
    if (!file.isEmpty())
        m_command->setText(file);
}

void ToolDialog::browseForWorkingDirectory()
{
    const QString current = m_workingDirectory->text().isEmpty() ? m_command->text()
                                                                 : m_workingDirectory->text();
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Choose folder"),
                                                          browseStartDir(current));
    if (!dir.isEmpty())
        m_workingDirectory->setText(dir);
}

Tool ToolDialog::tool() const
{
    Tool t = m_original;
    t.name = m_name->text().trimmed();
    t.kind = m_program->isChecked() ? Tool::Kind::Program : Tool::Kind::Link;
    t.command = m_command->text().trimmed();
    t.arguments = m_arguments->text().trimmed();
    t.workingDirectory = m_workingDirectory->text().trimmed();
    t.url = m_url->text().trimmed();
    t.startWithContext = m_startWithContext->isChecked();
    t.stopOnQuit = t.isProgram() && m_stopOnQuit->isChecked();
    return t;
}

QString ToolDialog::validationProblem() const
{
    const Tool t = tool();
    if (t.name.isEmpty())
        return tr("Give the tool a name.");
    if (t.isLink())
        return t.url.isEmpty() ? tr("Enter the link to open.") : QString();
    if (t.command.isEmpty())
        return tr("Choose the program to run.");
    // Bare names are looked up on PATH when the tool starts; paths must exist now.
    if (t.command.contains(u'/') && !QFileInfo::exists(expandHome(t.command)))
        return tr("“%1” does not exist.").arg(t.command);
    return {};
}

void ToolDialog::accept()
{
    if (const QString problem = validationProblem(); !problem.isEmpty()) {
        m_error->setText(problem);
        m_error->show();
        return;
    }
    QDialog::accept();
}

} // namespace familiar::ui
