#include "app/ToolRunner.h"

#include "app/Logging.h"
#include "platform/ToolOutput.h"

#include <QDeadlineTimer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThread>

#include <algorithm>
#include <chrono>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace familiar {
namespace {

constexpr auto kPollInterval = 2s;
constexpr int kRecordedLines = 500; // shown by recordedOutput()
constexpr auto kGracePeriod = 4s; // before a stopped tool is killed
constexpr auto kQuitPollInterval = 50ms;
constexpr auto kKillSettleTime = 500ms;
constexpr auto kStopRecheckDelay = 300ms;

namespace key {
const QString name = u"name"_s;
const QString stopOnQuit = u"stopOnQuit"_s;
const QString pid = u"pid"_s;
const QString token = u"token"_s;
} // namespace key

// The journal name of a tool's recorded output. Tool ids are unique and
// stay the same when the tool or its game is renamed.
QString outputName(const QString &toolId)
{
    return u"familiar-tool-"_s + toolId;
}

} // namespace

Result<QString> resolveExecutable(const QString &command)
{
    QString program = expandHome(command.trimmed());
    if (program.isEmpty())
        return failure(ToolRunner::tr("No program is set."));
    if (!program.contains(u'/')) {
        const QString found = QStandardPaths::findExecutable(program);
        if (found.isEmpty())
            return failure(ToolRunner::tr("“%1” was not found.").arg(program));
        program = found;
    }
    const QFileInfo file(program);
    if (!file.exists())
        return failure(ToolRunner::tr("“%1” does not exist.").arg(program));
    if (!file.isFile() || !file.isExecutable())
        return failure(
            ToolRunner::tr("“%1” is not executable (it may need chmod +x).").arg(program));
    return file.absoluteFilePath();
}

ToolRunner::ToolRunner(const QString &stateDir, QObject *parent)
    : QObject(parent),
      m_stateDir(stateDir)
{
    load();
    pollProcesses();
    m_pollTimer.setInterval(kPollInterval);
    connect(&m_pollTimer, &QTimer::timeout, this, &ToolRunner::pollProcesses);
    m_pollTimer.start();
}

ToolRunner::Key ToolRunner::keyFor(const QString &context, const QString &toolId)
{
    // Context names never contain '/', so the key splits back unambiguously.
    return context + u'/' + toolId;
}

bool ToolRunner::canRecordOutput()
{
    return platform::canRecordToolOutput();
}

void ToolRunner::setRecordsOutput(bool record)
{
    m_recordOutput = record && canRecordOutput();
    qCInfo(lcTools) << (m_recordOutput ? "Recording what tools print, from now on"
                                       : "Not recording what tools print");
}

Result<QString> ToolRunner::recordedOutput(const QString &toolId)
{
    return platform::recordedToolOutput(outputName(toolId), kRecordedLines);
}

Result<> ToolRunner::start(const QString &context, const Tool &tool)
{
    Q_ASSERT(tool.isProgram());
    if (isRunning(context, tool.id))
        return {};

    const Result<QString> program = resolveExecutable(tool.command);
    if (!program)
        return std::unexpected(program.error());

    const QString workingDirectory = expandHome(tool.workingDirectory.trimmed());
    platform::ProgramCall call{.program = *program,
                               .arguments = QProcess::splitCommand(tool.arguments)};
    if (m_recordOutput)
        call = platform::recordingOutput(outputName(tool.id), call);

    QProcess process;
    process.setProgram(call.program);
    process.setArguments(call.arguments);
    process.setWorkingDirectory(workingDirectory.isEmpty() ? QFileInfo(*program).absolutePath()
                                                           : workingDirectory);
    // Not recording: what the tool prints is dropped, as when it's started
    // from the desktop. Recording: the journal takes it over these.
    process.setStandardInputFile(QProcess::nullDevice());
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.setStandardOutputFile(QProcess::nullDevice());

    qint64 pid = 0;
    if (!process.startDetached(&pid))
        return failure(tr("Could not start “%1”: %2").arg(tool.name, process.errorString()));

    qCInfo(lcTools) << "Started" << tool.name << "pid" << pid;
    m_running.insert(keyFor(context, tool.id),
                     RunningTool{
                         .context = context,
                         .toolId = tool.id,
                         .name = tool.name,
                         .stopOnQuit = tool.stopOnQuit,
                         .pid = pid,
                         .token = platform::processToken(pid),
                     });
    notifyChanged();
    return {};
}

void ToolRunner::stop(const QString &context, const QString &toolId)
{
    const auto it = m_running.constFind(keyFor(context, toolId));
    if (it == m_running.constEnd())
        return;
    const RunningTool tool = *it;
    // The tool may have exited and its pid been reused since the last poll.
    if (!platform::isSameProcessRunning(tool.pid, tool.token)) {
        pollProcesses();
        return;
    }
    qCInfo(lcTools) << "Stopping" << tool.name << "pid" << tool.pid;
    platform::terminateProcessTree(tool.pid, platform::Termination::Graceful);
    QTimer::singleShot(kGracePeriod, this, [tool] {
        if (platform::isSameProcessRunning(tool.pid, tool.token)) {
            qCInfo(lcTools) << tool.name << "did not exit; killing it";
            platform::terminateProcessTree(tool.pid, platform::Termination::Forced);
        }
    });
    QTimer::singleShot(kStopRecheckDelay, this, &ToolRunner::pollProcesses);
}

QList<RunningTool> ToolRunner::toolsToStopOnQuit() const
{
    QList<RunningTool> tools = running();
    tools.removeIf([](const RunningTool &tool) { return !tool.stopOnQuit; });
    return tools;
}

void ToolRunner::stopAndWait(const QList<RunningTool> &tools, std::chrono::milliseconds gracePeriod)
{
    QList<RunningTool> pending;
    const auto waitForExit = [&pending](std::chrono::milliseconds timeout) {
        const QDeadlineTimer deadline(timeout);
        do {
            pending.removeIf([](const RunningTool &tool) {
                return !platform::isSameProcessRunning(tool.pid, tool.token);
            });
            if (pending.isEmpty())
                return;
            QThread::sleep(kQuitPollInterval);
        } while (!deadline.hasExpired());
    };

    for (const RunningTool &tool : tools) {
        if (!platform::isSameProcessRunning(tool.pid, tool.token))
            continue;
        qCInfo(lcTools) << "Stopping" << tool.name << "pid" << tool.pid;
        platform::terminateProcessTree(tool.pid, platform::Termination::Graceful);
        pending << tool;
    }
    waitForExit(gracePeriod);

    for (const RunningTool &tool : std::as_const(pending)) {
        qCInfo(lcTools) << tool.name << "did not exit; killing it";
        platform::terminateProcessTree(tool.pid, platform::Termination::Forced);
    }
    // A killed process takes a moment to disappear.
    waitForExit(kKillSettleTime);
    pollProcesses();
}

bool ToolRunner::isRunning(const QString &context, const QString &toolId) const
{
    return m_running.contains(keyFor(context, toolId));
}

QList<RunningTool> ToolRunner::running() const
{
    QList<RunningTool> list = m_running.values();
    std::sort(list.begin(), list.end(), [](const RunningTool &a, const RunningTool &b) {
        if (const int c = a.context.compare(b.context, Qt::CaseInsensitive); c != 0)
            return c < 0;
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
    return list;
}

void ToolRunner::renameContext(const QString &oldName, const QString &newName)
{
    QList<RunningTool> moved;
    for (auto it = m_running.begin(); it != m_running.end();) {
        if (it->context == oldName) {
            moved << *it;
            it = m_running.erase(it);
        } else {
            ++it;
        }
    }
    if (moved.isEmpty())
        return;
    for (RunningTool &tool : moved) {
        tool.context = newName;
        m_running.insert(keyFor(newName, tool.toolId), tool);
    }
    notifyChanged();
}

void ToolRunner::updateTool(const QString &context, const Tool &tool)
{
    const auto it = m_running.find(keyFor(context, tool.id));
    if (it == m_running.end())
        return;
    it->name = tool.name;
    it->stopOnQuit = tool.stopOnQuit;
    notifyChanged();
}

void ToolRunner::pollProcesses()
{
    const auto removed = m_running.removeIf([](QHash<Key, RunningTool>::iterator it) {
        return !platform::isSameProcessRunning(it->pid, it->token);
    });
    if (removed > 0)
        notifyChanged();
}

void ToolRunner::notifyChanged()
{
    persist();
    emit changed();
}

void ToolRunner::load()
{
    QFile file(m_stateDir + u"/running.json"_s);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    for (auto it = root.begin(); it != root.end(); ++it) {
        const QJsonObject entry = it.value().toObject();
        RunningTool tool;
        tool.context = it.key().section(u'/', 0, 0);
        tool.toolId = it.key().section(u'/', 1);
        tool.name = entry[key::name].toString(tool.toolId);
        tool.stopOnQuit = entry[key::stopOnQuit].toBool();
        tool.pid = entry[key::pid].toInteger();
        tool.token = entry[key::token].toString().toULongLong();
        m_running.insert(it.key(), tool);
    }
}

void ToolRunner::persist() const
{
    QJsonObject root;
    for (auto it = m_running.cbegin(); it != m_running.cend(); ++it) {
        root[it.key()] = QJsonObject{
            {key::name, it->name},
            {key::stopOnQuit, it->stopOnQuit},
            {key::pid, it->pid},
            // As a string: JSON numbers can't hold every 64-bit value exactly.
            {key::token, QString::number(it->token)},
        };
    }
    const QByteArray bytes = QJsonDocument(root).toJson();
    QSaveFile file(m_stateDir + u"/running.json"_s);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        qCWarning(lcTools) << "Cannot save running tools:" << file.errorString();
}

} // namespace familiar
