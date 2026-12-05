#include "ui/MainWindow.h"

#include "app/Settings.h"
#include "app/ToolRunner.h"
#include "core/NoteStore.h"
#include "ui/ContextDialogs.h"
#include "ui/ErrorMessage.h"
#include "ui/PageEditor.h"
#include "ui/PagesPanel.h"
#include "ui/Theme.h"
#include "ui/ToolsPanel.h"

#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStatusBar>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace familiar::ui {
namespace {
constexpr int kStatusTimeoutMs = 5000;
constexpr QSize kDefaultSize(1000, 680);
} // namespace

MainWindow::MainWindow(NoteStore &notes, ToolStore &tools, ToolRunner &runner, Settings &settings,
                       QWidget *parent)
    : QMainWindow(parent),
      m_notes(notes),
      m_runner(runner),
      m_settings(settings)
{
    setWindowTitle(tr("Familiar"));
    resize(kDefaultSize);

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(10, 10, 10, 4);
    layout->addWidget(createContextBar());

    m_tools = new ToolsPanel(notes, tools, runner, this);
    m_pages = new PagesPanel(notes, this);
    m_editor = new PageEditor(notes, this);

    auto *left = new QWidget(this);
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->addWidget(m_tools, 0);
    leftLayout->addWidget(m_pages, 1);

    m_splitter = new QSplitter(Qt::Horizontal, this);
    m_splitter->addWidget(left);
    m_splitter->addWidget(m_editor);
    m_splitter->setStretchFactor(0, 0);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setSizes({300, 700});

    m_body = new QWidget(central);
    auto *bodyLayout = new QHBoxLayout(m_body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->addWidget(m_splitter);
    layout->addWidget(m_body, 1);

    m_emptyHint = new QLabel(central);
    m_emptyHint->setAlignment(Qt::AlignCenter);
    m_emptyHint->setStyleSheet(theme::textColor(theme::kMuted) + u" font-size: 12pt;"_s);
    layout->addWidget(m_emptyHint, 1);

    setCentralWidget(central);
    statusBar();

    connect(m_pages, &PagesPanel::pageSelected, m_editor, &PageEditor::openPage);
    connect(m_pages, &PagesPanel::aboutToModifyPages, m_editor, &PageEditor::save);
    connect(m_pages, &PagesPanel::clearDoneRequested, m_editor, &PageEditor::clearDoneItems);
    connect(m_pages, &PagesPanel::searchChanged, m_editor, &PageEditor::setSearchText);
    connect(m_tools, &ToolsPanel::statusMessage, this, &MainWindow::showStatus);
    connect(m_pages, &PagesPanel::statusMessage, this, &MainWindow::showStatus);
    connect(m_editor, &PageEditor::statusMessage, this, &MainWindow::showStatus);

    restoreGeometry(m_settings.mainWindowGeometry());
    m_splitter->restoreState(m_settings.mainWindowSplitterState());
    reloadContexts();
}

QWidget *MainWindow::createContextBar()
{
    auto *bar = new QWidget(this);
    auto *layout = new QHBoxLayout(bar);
    layout->setContentsMargins(0, 0, 0, 0);

    layout->addWidget(new QLabel(tr("Game"), bar));
    m_contextBox = new QComboBox(bar);
    m_contextBox->setMinimumWidth(280);
    connect(m_contextBox, &QComboBox::activated, this, [this](int index) {
        const QString context = m_contextBox->itemText(index);
        if (context != m_context)
            emit contextSelected(context);
    });
    layout->addWidget(m_contextBox);

    auto *create = new QToolButton(bar);
    create->setText(tr("+ New"));
    create->setToolTip(tr("New game"));
    connect(create, &QToolButton::clicked, this, &MainWindow::createContext);
    layout->addWidget(create);

    m_contextActions = new QToolButton(bar);
    m_contextActions->setText(u"⋯"_s);
    m_contextActions->setToolTip(tr("Game actions"));
    m_contextActions->setPopupMode(QToolButton::InstantPopup);
    auto *menu = new QMenu(m_contextActions);
    menu->addAction(tr("Rename…"), this, &MainWindow::renameContext);
    menu->addAction(tr("Open folder"), this, [this] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(m_notes.contextDir(m_context)));
    });
    menu->addSeparator();
    menu->addAction(tr("Delete…"), this, &MainWindow::deleteContext);
    m_contextActions->setMenu(menu);
    layout->addWidget(m_contextActions);
    layout->addStretch();

    auto *settings = new QToolButton(bar);
    settings->setText(tr("⚙ Settings"));
    connect(settings, &QToolButton::clicked, this, &MainWindow::settingsRequested);
    layout->addWidget(settings);
    return bar;
}

void MainWindow::setContext(const QString &context)
{
    if (context == m_context) {
        reloadFromDisk();
        return;
    }
    m_editor->setContext(context);
    m_context = context;
    reloadContexts();
    m_tools->setContext(context);
    m_pages->setContext(context);
}

void MainWindow::reloadFromDisk()
{
    reloadContexts();
    m_tools->reload();
    m_pages->reload();
    m_editor->reloadFromDisk();
}

void MainWindow::saveEdits()
{
    m_editor->save();
}

void MainWindow::reloadContexts()
{
    const QStringList contexts = m_notes.contexts();
    {
        const QSignalBlocker blocker(m_contextBox);
        m_contextBox->clear();
        m_contextBox->addItems(contexts);
        m_contextBox->setCurrentIndex(int(contexts.indexOf(m_context)));
    }

    const bool hasContext = !m_context.isEmpty();
    m_body->setVisible(hasContext);
    m_emptyHint->setVisible(!hasContext);
    m_emptyHint->setText(contexts.isEmpty() ? tr("Create a game with “+ New” to get started.")
                                            : tr("Pick a game above."));
    m_contextActions->setEnabled(hasContext);
    setWindowTitle(hasContext ? tr("%1 — Familiar").arg(m_context) : tr("Familiar"));
}

void MainWindow::createContext()
{
    if (const std::optional<QString> created = promptNewContext(this, m_notes))
        emit contextSelected(*created);
}

void MainWindow::renameContext()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Rename game"), tr("New name:"),
                                               QLineEdit::Normal, m_context, &ok);
    if (!ok || name.trimmed().isEmpty() || name == m_context)
        return;
    m_editor->save();
    const Result<QString> renamed = m_notes.renameContext(m_context, name);
    if (!renamed) {
        showError(this, tr("Rename game"), renamed.error());
        return;
    }
    m_runner.renameContext(m_context, *renamed);
    emit contextRenamed(*renamed);
}

void MainWindow::deleteContext()
{
    const QList<RunningTool> running = m_runner.running();
    const auto stillRunning = std::count_if(
        running.cbegin(), running.cend(),
        [&](const RunningTool &t) { return t.context == m_context; });
    QString question = tr("Move “%1” (all its pages and tools) to the trash?").arg(m_context);
    if (stillRunning > 0)
        question += u"\n\n"_s
            + tr("%n of its tools are still running. They keep running and stay listed under "
                 "“Also running”, so you can stop them.",
                 nullptr, int(stillRunning));
    if (QMessageBox::question(this, tr("Delete game"), question) != QMessageBox::Yes)
        return;

    m_editor->save();
    if (auto deleted = m_notes.deleteContext(m_context); !deleted) {
        showError(this, tr("Delete game"), deleted.error());
        return;
    }
    emit contextSelected(m_notes.contexts().value(0));
}

void MainWindow::showStatus(const QString &message)
{
    statusBar()->showMessage(message, kStatusTimeoutMs);
}

void MainWindow::saveWindowState()
{
    m_settings.setMainWindowGeometry(saveGeometry());
    m_settings.setMainWindowSplitterState(m_splitter->saveState());
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    m_editor->save();
    saveWindowState();
    event->accept();
}

void MainWindow::hideEvent(QHideEvent *event)
{
    m_editor->save();
    QMainWindow::hideEvent(event);
}

} // namespace familiar::ui
