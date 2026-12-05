#pragma once

#include "app/Command.h"
#include "core/Result.h"

#include <QLocalServer>
#include <QObject>

// Single-instance support: the first `familiar` process listens on a local
// socket; later invocations send it their request and exit.
//
// There is one instance per settings folder (see Paths::configDir), so a
// development build and the installed app never talk to each other, and moving
// the notes doesn't change which instance is found.
namespace familiar {

// Delivers `request` to the instance running for `configDir`.
// Returns false if no instance is running.
[[nodiscard]] bool sendToRunningInstance(const QString &configDir, const Request &request);

class InstanceServer final : public QObject {
    Q_OBJECT

public:
    explicit InstanceServer(const QString &configDir, QObject *parent = nullptr);

    [[nodiscard]] Result<> listen();
    // Stops listening, so that a new instance can take over (a restart).
    void close();

signals:
    void requestReceived(const familiar::Request &request);

private:
    void acceptConnections();

    QString m_configDir;
    QLocalServer m_server;
};

} // namespace familiar
