#include "ui/ToolsPanel.h"

#include "app/Logging.h"
#include "app/ToolLauncher.h"
#include "app/ToolRunner.h"
#include "core/NoteStore.h"
#include "core/ToolStore.h"
#include "ui/ErrorMessage.h"
#include "ui/Theme.h"
#include "ui/ToolDialog.h"
#include "ui/Widgets.h"

#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSet>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace familiar::ui {
namespace {

constexpr int kToolIdRole = Qt::UserRole;
constexpr int kMaxVisibleTools = 8;
constexpr int kMaxVisibleAlsoRunning = 4;
constexpr int kButtonWidth = 64;
constexpr QSize kOutputWindowSize{760, 460};

QString outputText(const QString &toolId)
{
    const Result<QString> output = ToolRunner::recordedOutput(toolId);
    if (!output)
        return output.error();
    if (output->trimmed().isEmpty()) {
        return QCoreApplication::translate(
            "ToolsPanel",
            "Nothing recorded for this tool.\n\nTo see what it prints, turn on “Record what "
            "tools print” in Settings, then start the tool again.");
    }
    return *output;
}

// What a tool printed while recording was on, with a Refresh button.
void showToolOutput(QWidget *parent, const QString &toolName, const QString &toolId)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(QCoreApplication::translate("ToolsPanel", "Output of %1").arg(toolName));
    dialog.resize(kOutputWindowSize);
    auto *layout = new QVBoxLayout(&dialog);
    auto *text = new QPlainTextEdit(&dialog);
    text->setReadOnly(true);
    text->setLineWrapMode(QPlainTextEdit::NoWrap);
    text->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    layout->addWidget(text, 1);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    QPushButton *refresh = buttons->addButton(QCoreApplication::translate("ToolsPanel", "Refresh"),
                                              QDialogButtonBox::ActionRole);
    layout->addWidget(buttons);

    const auto load = [text, toolId] {
        text->setPlainText(outputText(toolId));
        text->moveCursor(QTextCursor::End); // newest at the bottom, in view
    };
    QObject::connect(refresh, &QPushButton::clicked, &dialog, load);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    load();
    dialog.exec();
}

struct RowSpec {
    QString marker; // "●" or "↗"
    const char *markerColor = theme::kInactive;
    QString markerToolTip;
    QString html; // name, possibly with a muted detail
    QString buttonText;
};

// One list row: status marker, name, action button.
void addRow(QListWidget *list, const RowSpec &spec, const QString &toolId, const QObject *context,
            std::function<void()> onButton)
{
    auto *item = new QListWidgetItem(list);
    item->setData(kToolIdRole, toolId);

    auto *row = new QWidget(list);
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(6, 2, 4, 2);
    auto *marker = new QLabel(spec.marker, row);
    marker->setFixedWidth(14);
    marker->setStyleSheet(theme::textColor(spec.markerColor));
    marker->setToolTip(spec.markerToolTip);
    auto *button = new QPushButton(spec.buttonText, row);
    button->setFixedWidth(kButtonWidth);
    QObject::connect(button, &QPushButton::clicked, context, std::move(onButton));
    layout->addWidget(marker);
    layout->addWidget(elidingRichLabel(spec.html, row), 1);
    layout->addWidget(button);

    item->setSizeHint(row->sizeHint());
    list->setItemWidget(item, row);
}

QString mutedDetail(const QString &name, const QString &detail)
{
    return u"%1  <span style='%2'>(%3)</span>"_s.arg(
        name.toHtmlEscaped(), theme::textColor(theme::kMuted), detail.toHtmlEscaped());
}

} // namespace

ToolsPanel::ToolsPanel(const NoteStore &notes, ToolStore &tools, ToolRunner &runner,
                       QWidget *parent)
    : QWidget(parent),
      m_notes(notes),
      m_toolStore(tools),
      m_runner(runner)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(sectionLabel(tr("TOOLS"), this));

    m_toolList = new QListWidget(this);
    m_toolList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_toolList->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_toolList, &QListWidget::customContextMenuRequested, this, &ToolsPanel::showToolMenu);
    connect(m_toolList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        if (const Tool *tool = toolForItem(item))
            editTool(*tool);
    });
    layout->addWidget(m_toolList);

    auto *buttons = new QHBoxLayout;
    auto *add = new QPushButton(tr("+ Add tool"), this);
    connect(add, &QPushButton::clicked, this, [this] { editTool(Tool{}); });
    m_startAll = new QPushButton(tr("Start all"), this);
    m_startAll->setToolTip(tr("Start every program that isn't running (links are not opened)"));
    connect(m_startAll, &QPushButton::clicked, this, [this] {
        for (const Tool &tool : std::as_const(m_tools)) {
            if (tool.isProgram() && !m_runner.isRunning(m_context, tool.id))
                launch(tool);
        }
    });
    buttons->addWidget(add);
    buttons->addWidget(m_startAll);
    buttons->addStretch();
    layout->addLayout(buttons);

    m_alsoRunningSection = new QWidget(this);
    auto *alsoLayout = new QVBoxLayout(m_alsoRunningSection);
    alsoLayout->setContentsMargins(0, 0, 0, 0);
    alsoLayout->addWidget(sectionLabel(tr("ALSO RUNNING"), m_alsoRunningSection));
    m_alsoRunningList = new QListWidget(m_alsoRunningSection);
    m_alsoRunningList->setSelectionMode(QAbstractItemView::NoSelection);
    m_alsoRunningList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    alsoLayout->addWidget(m_alsoRunningList);
    layout->addWidget(m_alsoRunningSection);
    m_alsoRunningSection->hide();

    connect(&m_runner, &ToolRunner::changed, this, &ToolsPanel::reload);
}

void ToolsPanel::setContext(const QString &context)
{
    m_context = context;
    reload();
}

void ToolsPanel::reload()
{
    reloadTools();
    reloadAlsoRunning();
}

void ToolsPanel::reloadTools()
{
    m_toolList->clear();
    m_tools.clear();
    if (!m_context.isEmpty()) {
        Result<QList<Tool>> loaded = m_toolStore.load(m_context);
        if (loaded)
            m_tools = std::move(*loaded);
        else
            qCWarning(lcUi).noquote() << loaded.error();
            emit statusMessage(loaded.error());
    }

    for (const Tool &tool : std::as_const(m_tools)) {
        RowSpec spec;
        spec.html = tool.name.toHtmlEscaped();
        if (tool.isLink()) {
            spec.marker = u"↗"_s;
            spec.markerColor = theme::kInfo;
            spec.markerToolTip = tr("Link");
            spec.buttonText = tr("Open");
        } else {
            const bool running = m_runner.isRunning(m_context, tool.id);
            spec.marker = u"●"_s;
            spec.markerColor = running ? theme::kPositive : theme::kInactive;
            spec.markerToolTip = running ? tr("Running") : tr("Not running");
            spec.buttonText = running ? tr("Stop") : tr("Start");
        }
        addRow(m_toolList, spec, tool.id, this, [this, id = tool.id] {
            const auto it = std::find_if(m_tools.cbegin(), m_tools.cend(),
                                         [&](const Tool &t) { return t.id == id; });
            if (it == m_tools.cend())
                return;
            if (it->isProgram() && m_runner.isRunning(m_context, it->id))
                m_runner.stop(m_context, it->id);
            else
                launch(*it);
        });
    }
    if (m_tools.isEmpty()) {
        auto *hint = new QListWidgetItem(tr("No tools yet. Add companion apps or links."),
                                         m_toolList);
        hint->setFlags(Qt::NoItemFlags);
    }
    m_startAll->setEnabled(
        std::any_of(m_tools.cbegin(), m_tools.cend(), [](const Tool &t) { return t.isProgram(); }));
    fitListToRows(m_toolList, kMaxVisibleTools);
}

void ToolsPanel::reloadAlsoRunning()
{
    QSet<QString> listedIds;
    for (const Tool &tool : std::as_const(m_tools))
        listedIds.insert(tool.id);
    const QStringList contexts = m_notes.contexts();

    m_alsoRunningList->clear();
    for (const RunningTool &tool : m_runner.running()) {
        if (tool.context == m_context && listedIds.contains(tool.toolId))
            continue;
        QString origin = tool.context;
        if (!contexts.contains(tool.context))
            origin = tr("%1, deleted").arg(tool.context);
        else if (tool.context == m_context)
            origin = tr("removed tool");

        RowSpec spec{
            .marker = u"●"_s,
            .markerColor = theme::kPositive,
            .markerToolTip = tr("Running"),
            .html = mutedDetail(tool.name, origin),
            .buttonText = tr("Stop"),
        };
        addRow(m_alsoRunningList, spec, tool.toolId, this,
               [this, context = tool.context, id = tool.toolId] { m_runner.stop(context, id); });
    }
    fitListToRows(m_alsoRunningList, kMaxVisibleAlsoRunning);
    m_alsoRunningSection->setVisible(m_alsoRunningList->count() > 0);
}

void ToolsPanel::launch(const Tool &tool)
{
    if (auto ok = launchTool(m_runner, m_context, tool); !ok) {
        showError(this, tr("Start %1").arg(tool.name), ok.error());
        return;
    }
    emit statusMessage(tool.isLink() ? tr("Opened %1").arg(tool.name)
                                     : tr("Started %1").arg(tool.name));
}

void ToolsPanel::editTool(const Tool &tool)
{
    ToolDialog dialog(tool, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const Result<Tool> saved = m_toolStore.upsert(m_context, dialog.tool());
    if (!saved) {
        showError(this, tr("Save tool"), saved.error());
        return;
    }
    m_runner.updateTool(m_context, *saved);
    reload();
}

void ToolsPanel::removeTool(const Tool &tool)
{
    const auto answer = QMessageBox::question(this, tr("Remove tool"),
                                              tr("Remove “%1” from this game?").arg(tool.name));
    if (answer != QMessageBox::Yes)
        return;
    if (auto ok = m_toolStore.remove(m_context, tool.id); !ok) {
        showError(this, tr("Remove tool"), ok.error());
        return;
    }
    reload();
}

void ToolsPanel::showToolMenu(const QPoint &position)
{
    QMenu menu(this);
    if (const Tool *found = toolForItem(m_toolList->itemAt(position))) {
        const Tool tool = *found;
        menu.addAction(tr("Edit…"), this, [this, tool] { editTool(tool); });
        if (tool.isProgram() && ToolRunner::canRecordOutput()) {
            menu.addAction(tr("Show output…"), this,
                           [this, tool] { showToolOutput(this, tool.name, tool.id); });
        }
        menu.addSeparator();
        menu.addAction(tr("Remove…"), this, [this, tool] { removeTool(tool); });
    } else {
        menu.addAction(tr("Add tool…"), this, [this] { editTool(Tool{}); });
    }
    menu.exec(m_toolList->viewport()->mapToGlobal(position));
}

const Tool *ToolsPanel::toolForItem(const QListWidgetItem *item) const
{
    if (!item)
        return nullptr;
    const QString id = item->data(kToolIdRole).toString();
    const auto it = std::find_if(m_tools.cbegin(), m_tools.cend(),
                                 [&](const Tool &t) { return t.id == id; });
    return it != m_tools.cend() ? &*it : nullptr;
}

} // namespace familiar::ui
