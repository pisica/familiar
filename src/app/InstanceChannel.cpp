#include "app/InstanceChannel.h"

#include "app/Logging.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QDir>
#include <QLocalSocket>

using namespace Qt::StringLiterals;

namespace familiar {
namespace {

// Wire format: [quint8 protocol version][QString command][QString context],
// serialized with a fixed QDataStream version.
constexpr quint8 kProtocolVersion = 1;
constexpr QDataStream::Version kStreamVersion = QDataStream::Qt_6_5;
constexpr int kConnectTimeoutMs = 500;
constexpr int kReplyTimeoutMs = 1000;
const QByteArray kAcknowledgement = "ok";

QString serverName(const QString &configDir)
{
    const QByteArray pathHash = QCryptographicHash::hash(QDir::cleanPath(configDir).toUtf8(),
                                                         QCryptographicHash::Sha1)
                                    .toHex()
                                    .left(10);
    const QString user = qEnvironmentVariable("USER", qEnvironmentVariable("USERNAME"));
    return u"familiar-%1-%2"_s.arg(user, QString::fromLatin1(pathHash));
}

} // namespace

bool sendToRunningInstance(const QString &configDir, const Request &request)
{
    QLocalSocket socket;
    socket.connectToServer(serverName(configDir));
    if (!socket.waitForConnected(kConnectTimeoutMs))
        return false;

    QByteArray message;
    QDataStream out(&message, QIODevice::WriteOnly);
    out.setVersion(kStreamVersion);
    out << kProtocolVersion << commandName(request.command) << request.context;
    socket.write(message);
    socket.waitForBytesWritten(kReplyTimeoutMs);
    if (!socket.waitForReadyRead(kReplyTimeoutMs))
        qCWarning(lcIpc) << "The running instance did not acknowledge the request";
    return true;
}

InstanceServer::InstanceServer(const QString &configDir, QObject *parent)
    : QObject(parent),
      m_configDir(configDir)
{
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    connect(&m_server, &QLocalServer::newConnection, this, &InstanceServer::acceptConnections);
}

Result<> InstanceServer::listen()
{
    const QString name = serverName(m_configDir);
    if (m_server.listen(name))
        return {};
    // We only get here after nobody answered on this name, so a socket file
    // left behind by a crashed instance is stale: remove it and retry.
    QLocalServer::removeServer(name);
    if (m_server.listen(name))
        return {};
    return failure(tr("Cannot listen for commands: %1").arg(m_server.errorString()));
}

void InstanceServer::close()
{
    m_server.close();
}

void InstanceServer::acceptConnections()
{
    while (QLocalSocket *socket = m_server.nextPendingConnection()) {
        connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
        connect(socket, &QLocalSocket::readyRead, this, [this, socket] {
            QDataStream in(socket);
            in.setVersion(kStreamVersion);
            in.startTransaction();
            quint8 version = 0;
            QString command;
            QString context;
            in >> version >> command >> context;
            if (!in.commitTransaction())
                return; // incomplete: wait for the rest

            socket->write(kAcknowledgement);
            socket->flush();
            socket->disconnectFromServer();

            if (version != kProtocolVersion) {
                qCWarning(lcIpc) << "Ignoring request with protocol version" << version;
                return;
            }
            const std::optional<Command> parsed = parseCommand(command);
            if (!parsed) {
                qCWarning(lcIpc) << "Ignoring unknown command" << command;
                return;
            }
            emit requestReceived({.command = *parsed, .context = context});
        });
    }
}

} // namespace familiar
