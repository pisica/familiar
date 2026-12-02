#pragma once

#include "app/Command.h"
#include "core/Result.h"

#include <QLocalServer>
#include <QObject>

// Single-instance support: the first `familiar` process listens on a local
// socket; later invocations send it their request and exit.
//
// There is one instance per data folder, so a development build and the
// installed app never talk to each other.
namespace familiar {

// Delivers `request` to the instance running for `dataDir`.
// Returns false if no instance is running.
[[nodiscard]] bool sendToRunningInstance(const QString &dataDir, const Request &request);

class InstanceServer final : public QObject {
    Q_OBJECT

public:
    explicit InstanceServer(const QString &dataDir, QObject *parent = nullptr);

    [[nodiscard]] Result<> listen();

signals:
    void requestReceived(const familiar::Request &request);

private:
    void acceptConnections();

    QString m_dataDir;
    QLocalServer m_server;
};

} // namespace familiar
