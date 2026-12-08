#include "ui/SettingsDialog.h"

#include "app/Logging.h"
#include "platform/MenuEntry.h"
#include "ui/AppIcon.h"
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

    // Notes folder
    auto *notes = new QGroupBox(tr("Notes folder"), this);
    auto *notesLayout = new QVBoxLayout(notes);
    auto *notesRow = new QHBoxLayout;
    auto *folder = new QLabel(current.dataFolder, notes);
    folder->setWordWrap(true);
    folder->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *move = new QPushButton(tr("Move…"), notes);
    move->setEnabled(!current.dataFolderFixed);
    notesRow->addWidget(folder, 1);
    notesRow->addWidget(move);
    auto *notesHint = new QLabel(
        current.dataFolderFixed
            ? tr("Chosen when Familiar was started (--data, FAMILIAR_DATA or a development "
                 "build), so it can't be moved here.")
            : tr("Where your games' notes are kept. You can move them, for example into a "
                 "folder you sync between computers. Familiar restarts after a move."),
        notes);
    notesHint->setWordWrap(true);
    notesHint->setStyleSheet(theme::textColor(theme::kMuted));
    notesLayout->addLayout(notesRow);
    notesLayout->addWidget(notesHint);
    layout->addWidget(notes);
    connect(move, &QPushButton::clicked, this, &SettingsDialog::moveDataFolderRequested);

    // Applications menu: for a downloaded AppImage, which nothing installs.
    if (platform::canAddMenuEntry()) {
        auto *menu = new QGroupBox(tr("Applications menu"), this);
        auto *menuLayout = new QVBoxLayout(menu);
        m_menuEntryState = new QLabel(menu);
        m_menuEntryState->setWordWrap(true);
        m_menuEntryState->setTextInteractionFlags(Qt::TextSelectableByMouse);
        auto *buttonRow = new QHBoxLayout;
        m_addMenuEntry = new QPushButton(menu);
        m_removeMenuEntry = new QPushButton(tr("Remove from menu"), menu);
        buttonRow->addWidget(m_addMenuEntry);
        buttonRow->addWidget(m_removeMenuEntry);
        buttonRow->addStretch();
        menuLayout->addWidget(m_menuEntryState);
        menuLayout->addLayout(buttonRow);
        layout->addWidget(menu);

        connect(m_addMenuEntry, &QPushButton::clicked, this, [this] {
            const QString program = platform::currentProgram();
            if (auto added = platform::addMenuEntry(program, appIconImages()); !added)
                showProblem(added.error());
            else
                qCInfo(lcUi) << "Added to the applications menu:" << program;
            showMenuEntryState();
        });
        connect(m_removeMenuEntry, &QPushButton::clicked, this, [this] {
            if (auto removed = platform::removeMenuEntry(); !removed)
                showProblem(removed.error());
            else
                qCInfo(lcUi) << "Removed from the applications menu";
            showMenuEntryState();
        });
        showMenuEntryState();
    }

    m_error = new QLabel(this);
    m_error->setWordWrap(true);
    m_error->setStyleSheet(theme::textColor(theme::kError));
    m_error->hide();
    layout->addWidget(m_error);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &SettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &SettingsDialog::reject);
    layout->addWidget(buttons);

    // A new window is made at most 2/3 of the screen's height, which squeezes
    // the wrapped texts: ask for the height the contents need at this width.
    setMinimumHeight(layout->totalHeightForWidth(qMax(kMinimumWidth, sizeHint().width())));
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

void SettingsDialog::showMenuEntryState()
{
    const QString entry = platform::menuEntryProgram();
    const bool has = platform::hasMenuEntry();
    if (!has) {
        m_menuEntryState->setText(
            tr("Add Familiar to your applications menu to start it from there."));
        m_addMenuEntry->setText(tr("Add to menu"));
    } else if (entry == platform::currentProgram()) {
        m_menuEntryState->setText(tr("Familiar is in your applications menu."));
    } else {
        m_menuEntryState->setText(
            tr("Your applications menu starts another copy of Familiar: %1").arg(entry));
        m_addMenuEntry->setText(tr("Start this copy instead"));
    }
    m_addMenuEntry->setVisible(!has || entry != platform::currentProgram());
    m_removeMenuEntry->setVisible(has);
}

void SettingsDialog::showProblem(const QString &problem)
{
    qCWarning(lcUi).noquote() << problem;
    m_error->setText(problem);
    m_error->show();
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
