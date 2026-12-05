#include "app/Logging.h"

#include "app/LogFile.h"

#include <QDateTime>
#include <QGuiApplication>
#include <QSysInfo>

#include "Version.h"

using namespace Qt::StringLiterals;

Q_LOGGING_CATEGORY(lcApp, "familiar.app", QtInfoMsg)
Q_LOGGING_CATEGORY(lcIpc, "familiar.ipc", QtInfoMsg)
Q_LOGGING_CATEGORY(lcTools, "familiar.tools", QtInfoMsg)
Q_LOGGING_CATEGORY(lcHotkeys, "familiar.hotkeys", QtInfoMsg)
Q_LOGGING_CATEGORY(lcUi, "familiar.ui", QtInfoMsg)

namespace familiar {
namespace {

// Set once by logToFile(), then only read. Never destroyed: Qt may still log
// while static objects are being torn down at exit.
LogFile *g_logFile = nullptr;
QtMessageHandler g_terminalHandler = nullptr;

QChar levelLetter(QtMsgType type)
{
    switch (type) {
    case QtDebugMsg:
        return u'D';
    case QtInfoMsg:
        return u'I';
    case QtWarningMsg:
        return u'W';
    case QtCriticalMsg:
        return u'C';
    case QtFatalMsg:
        return u'F';
    }
    return u'?';
}

void handleMessage(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    g_logFile->writeLine(formatLogLine(type, context.category, message));
    if (g_terminalHandler)
        g_terminalHandler(type, context, message); // last: for QtFatalMsg it aborts
}

} // namespace

QString formatLogLine(QtMsgType type, const char *category, const QString &message)
{
    QString text = message;
    text.replace(u'\n', u"\n    "_s); // continuation lines stay readable
    return u"%1 %2 %3  %4"_s.arg(
        QDateTime::currentDateTime().toString(u"yyyy-MM-dd HH:mm:ss.zzz"_s), levelLetter(type),
        QLatin1StringView(category ? category : "default"), text);
}

QString startupSummary(const QString &dataDir)
{
    const QString session = qEnvironmentVariable("XDG_SESSION_TYPE", u"unknown"_s);
    return u"Familiar %1 starting. Qt %2, %3, %4 session (Qt platform %5). Data folder: %6"_s
        .arg(QLatin1StringView(kVersion), QLatin1StringView(qVersion()),
             QSysInfo::prettyProductName(), session, QGuiApplication::platformName(), dataDir);
}

bool logToFile(const QString &path)
{
    if (g_logFile)
        return true;
    auto *file = new LogFile(path);
    if (!file->open()) {
        delete file;
        return false;
    }
    g_logFile = file;
    g_terminalHandler = qInstallMessageHandler(handleMessage);
    return true;
}

} // namespace familiar
