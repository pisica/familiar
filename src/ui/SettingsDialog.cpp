#include "ui/SettingsDialog.h"

#include "ui/Theme.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>

#include <cmath>

using namespace Qt::StringLiterals;

namespace familiar::ui {
namespace {

constexpr int kMinimumWidth = 460;

int toPercent(double fraction)
{
    return int(std::lround(fraction * 100));
}

QString percentText(int percent)
{
    return u"%1%"_s.arg(percent);
}

} // namespace

SettingsDialog::SettingsDialog(const Values &current, ApplyFunction apply, QWidget *parent)
    : QDialog(parent),
      m_apply(std::move(apply))
{
    setWindowTitle(tr("Settings — Familiar"));
    setMinimumWidth(kMinimumWidth);
    auto *layout = new QVBoxLayout(this);

    // Hotkeys
    auto *keys = new QGroupBox(tr("Hotkeys"), this);
    auto *keyForm = new QFormLayout(keys);
    for (const HotkeyAction action : kHotkeyActions) {
        const auto found = current.hotkeys.find(action);
        auto *edit = new QKeySequenceEdit(
            found != current.hotkeys.end() ? found->second : QKeySequence(), keys);
        edit->setMaximumSequenceLength(1);
        edit->setClearButtonEnabled(true);
        keyForm->addRow(Settings::displayName(action), edit);
        m_hotkeyEdits[action] = edit;
    }
    auto *keyHint = new QLabel(tr("Click a field and press the keys. They work while a game "
                                  "has focus. Clear a field to turn that hotkey off."),
                               keys);
    keyHint->setWordWrap(true);
    keyHint->setContentsMargins(0, 6, 0, 8);
    keyHint->setStyleSheet(theme::textColor(theme::kMuted));
    keyForm->addRow(keyHint);
    auto *defaults = new QPushButton(tr("Restore defaults"), keys);
    connect(defaults, &QPushButton::clicked, this, [this] {
        for (const auto &[action, edit] : m_hotkeyEdits)
            edit->setKeySequence(Settings::defaultHotkey(action));
    });
    keyForm->addRow(QString(), defaults);
    layout->addWidget(keys);

    // Overlay
    auto *overlay = new QGroupBox(tr("Overlay"), this);
    auto *overlayForm = new QFormLayout(overlay);
    auto *opacityRow = new QWidget(overlay);
    auto *opacityLayout = new QHBoxLayout(opacityRow);
    opacityLayout->setContentsMargins(0, 0, 0, 0);
    m_opacity = new QSlider(Qt::Horizontal, opacityRow);
    m_opacity->setRange(toPercent(Settings::kMinOverlayOpacity),
                        toPercent(Settings::kMaxOverlayOpacity));
    m_opacity->setValue(toPercent(current.overlayOpacity));
    m_opacityValue = new QLabel(percentText(m_opacity->value()), opacityRow);
    m_opacityValue->setMinimumWidth(40);
    opacityLayout->addWidget(m_opacity, 1);
    opacityLayout->addWidget(m_opacityValue);
    overlayForm->addRow(tr("Background opacity"), opacityRow);
    connect(m_opacity, &QSlider::valueChanged, this, [this](int percent) {
        m_opacityValue->setText(percentText(percent));
        emit overlayOpacityPreviewed(percent / 100.0);
    });
    layout->addWidget(overlay);

    // Tools
    auto *tools = new QGroupBox(tr("Tools"), this);
    auto *toolsLayout = new QVBoxLayout(tools);
    m_recordToolOutput = new QCheckBox(tr("Record what tools print (in the system journal)"), tools);
    m_recordToolOutput->setChecked(current.recordToolOutput);
    m_recordToolOutput->setEnabled(current.canRecordToolOutput);
    auto *recordHint = new QLabel(
        current.canRecordToolOutput
            ? tr("For finding out why a tool misbehaves: applies to tools started from now on; "
                 "right-click a tool to see its output. Off each time Familiar starts.")
            : tr("Not available: this system has no journal to record to."),
        tools);
    recordHint->setWordWrap(true);
    recordHint->setStyleSheet(theme::textColor(theme::kMuted));
    toolsLayout->addWidget(m_recordToolOutput);
    toolsLayout->addWidget(recordHint);
    layout->addWidget(tools);

    m_error = new QLabel(this);
    m_error->setWordWrap(true);
    m_error->setStyleSheet(theme::textColor(theme::kError));
    m_error->hide();
    layout->addWidget(m_error);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &SettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &SettingsDialog::reject);
    layout->addWidget(buttons);
}

SettingsDialog::Values SettingsDialog::values() const
{
    Values values;
    for (const auto &[action, edit] : m_hotkeyEdits)
        values.hotkeys[action] = edit->keySequence();
    values.overlayOpacity = m_opacity->value() / 100.0;
    values.recordToolOutput = m_recordToolOutput->isChecked();
    values.canRecordToolOutput = m_recordToolOutput->isEnabled();
    return values;
}

QStringList SettingsDialog::duplicateHotkeys() const
{
    QStringList problems;
    QList<QKeySequence> seen;
    for (const auto &[action, edit] : m_hotkeyEdits) {
        const QKeySequence sequence = edit->keySequence();
        if (sequence.isEmpty())
            continue;
        if (seen.contains(sequence))
            problems << tr("%1 is used for two actions.")
                            .arg(sequence.toString(QKeySequence::NativeText));
        seen << sequence;
    }
    return problems;
}

void SettingsDialog::accept()
{
    QStringList problems = duplicateHotkeys();
    if (problems.isEmpty() && m_apply)
        problems = m_apply(values());
    if (!problems.isEmpty()) {
        m_error->setText(problems.join(u'\n'));
        m_error->show();
        return;
    }
    QDialog::accept();
}

} // namespace familiar::ui
