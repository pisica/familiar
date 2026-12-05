#pragma once

#include "core/Result.h"
#include "core/Tool.h"
#include "platform/Process.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QTimer>

#include <chrono>

namespace familiar {

// A program started by Familiar that is still running. It carries its own name
// and settings, so it can be listed and stopped even after its context was
// switched away from, renamed or deleted, or the tool was removed.
struct RunningTool {
    QString context;
    QString toolId;
    QString name;
    bool stopOnQuit = false;
    qint64 pid = 0;
    platform::ProcessToken token = 0;
};

// Finds the executable for a tool's command: '~' is expanded, bare names are
// looked up on PATH. Fails with a message the user can act on.
[[nodiscard]] Result<QString> resolveExecutable(const QString &command);

// Starts program tools detached (they outlive Familiar unless marked
// stop-on-quit), tracks which are running, and stops them on request.
// The running set is persisted in <stateDir>/running.json, so it survives a
// restart of Familiar.
//
// What tools print is not kept, unless recording is turned on (it is off each
// time Familiar starts): then it goes to the system journal (see
// platform/ToolOutput.h), never to a file Familiar would have to keep small.
class ToolRunner final : public QObject {
    Q_OBJECT

public:
    explicit ToolRunner(const QString &stateDir, QObject *parent = nullptr);

    // Starts a program tool, unless it is already running.
    [[nodiscard]] Result<> start(const QString &context, const Tool &tool);
    // Asks the tool to exit; it is killed if it is still running a few seconds later.
    void stop(const QString &context, const QString &toolId);
    // Running tools whose "Stop when Familiar quits" option is on.
    [[nodiscard]] QList<RunningTool> toolsToStopOnQuit() const;
    // For quitting: asks each tool to exit, waits up to `gracePeriod` for them,
    // then kills the ones still running. Blocks; meant for shutdown only.
    void stopAndWait(const QList<RunningTool> &tools, std::chrono::milliseconds gracePeriod);

    [[nodiscard]] bool isRunning(const QString &context, const QString &toolId) const;
    [[nodiscard]] QList<RunningTool> running() const; // sorted by context, then name

    // Recording what tools print: applies to tools started from then on.
    [[nodiscard]] static bool canRecordOutput();
    [[nodiscard]] bool recordsOutput() const { return m_recordOutput; }
    void setRecordsOutput(bool record);
    // What a tool printed while recording was on: its last lines, with times.
    [[nodiscard]] static Result<QString> recordedOutput(const QString &toolId);
    // Keeps tracking a context's tools after the context was renamed.
    void renameContext(const QString &oldName, const QString &newName);
    // Picks up a running tool's edited name and settings.
    void updateTool(const QString &context, const Tool &tool);

signals:
    void changed();

private:
    using Key = QString; // "<context>/<tool id>"
    [[nodiscard]] static Key keyFor(const QString &context, const QString &toolId);

    void pollProcesses();
    void load();
    void persist() const;
    void notifyChanged();

    QString m_stateDir;
    bool m_recordOutput = false;
    QHash<Key, RunningTool> m_running;
    QTimer m_pollTimer;
};

} // namespace familiar
