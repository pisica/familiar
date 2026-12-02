#include "ui/QuitDialog.h"

#include "ui/Theme.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace familiar::ui {
namespace {

constexpr int kMinimumWidth = 420;

QString describe(const RunningTool &tool)
{
    return tool.context.isEmpty() ? tool.name : u"%1  (%2)"_s.arg(tool.name, tool.context);
}

} // namespace

QuitDialog::QuitDialog(const QList<RunningTool> &closing, const QList<RunningTool> &staying,
                       QWidget *parent)
    : QDialog(parent),
      m_closing(closing)
{
    setWindowTitle(tr("Quit Familiar"));
    setMinimumWidth(kMinimumWidth);
    auto *layout = new QVBoxLayout(this);

    auto *intro = new QLabel(tr("These tools are set to close along with Familiar. "
                                "Tick the ones you want to keep running:"),
                             this);
    intro->setWordWrap(true);
    layout->addWidget(intro);

    for (const RunningTool &tool : closing) {
        auto *keep = new QCheckBox(describe(tool), this);
        connect(keep, &QCheckBox::toggled, this, &QuitDialog::syncKeepAll);
        layout->addWidget(keep);
        m_keepBoxes << keep;
    }

    if (closing.size() > 1) {
        m_keepAll = new QCheckBox(tr("Keep all of them running"), this);
        m_keepAll->setTristate(false);
        connect(m_keepAll, &QCheckBox::clicked, this, [this](bool keepAll) {
            for (QCheckBox *box : std::as_const(m_keepBoxes)) {
                const QSignalBlocker blocker(box);
                box->setChecked(keepAll);
            }
            syncKeepAll();
        });
        layout->addSpacing(4);
        layout->addWidget(m_keepAll);
    }

    if (!staying.isEmpty()) {
        QStringList names;
        for (const RunningTool &tool : staying)
            names << describe(tool);
        auto *others = new QLabel(tr("Also running, and staying open: %1").arg(names.join(u", "_s)),
                                  this);
        others->setWordWrap(true);
        others->setStyleSheet(theme::textColor(theme::kMuted));
        layout->addSpacing(6);
        layout->addWidget(others);
    }

    auto *hint = new QLabel(tr("To change this for good, edit the tool and its "
                               "“Stop when Familiar quits” option."),
                            this);
    hint->setWordWrap(true);
    hint->setStyleSheet(theme::textColor(theme::kMuted));
    layout->addSpacing(6);
    layout->addWidget(hint);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    QPushButton *quit = buttons->addButton(tr("Quit"), QDialogButtonBox::AcceptRole);
    quit->setDefault(true);
    connect(buttons, &QDialogButtonBox::accepted, this, &QuitDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QuitDialog::reject);
    layout->addWidget(buttons);
}

QList<RunningTool> QuitDialog::toolsToStop() const
{
    QList<RunningTool> stop;
    for (qsizetype i = 0; i < m_closing.size(); ++i) {
        if (!m_keepBoxes[i]->isChecked())
            stop << m_closing[i];
    }
    return stop;
}

void QuitDialog::syncKeepAll()
{
    if (!m_keepAll)
        return;
    const bool all = std::all_of(m_keepBoxes.cbegin(), m_keepBoxes.cend(),
                                 [](const QCheckBox *box) { return box->isChecked(); });
    const QSignalBlocker blocker(m_keepAll);
    m_keepAll->setChecked(all);
}

} // namespace familiar::ui
