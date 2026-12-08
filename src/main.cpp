#include "app/Logging.h"
#include "app/Paths.h"
#include "Application.h"
#include "platform/AppImage.h"
#include "ui/Theme.h"
#include "Version.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>

#include <cstdio>

using namespace Qt::StringLiterals;

namespace {

struct Options {
    familiar::Request request;
    familiar::Paths paths;
};

// Exits the process (via QCommandLineParser) on --help, --version or bad usage.
Options parseCommandLine(const QApplication &app)
{
    QCommandLineParser parser;
    parser.setApplicationDescription(
        u"Familiar: a companion for your games (notes, goals and tools).\n\n"
        "Commands (sent to the running instance, which is started if needed):\n"
        "  show     show the overlay (default)\n"
        "  hide     hide the overlay\n"
        "  toggle   show or hide the overlay\n"
        "  quick    open the quick-note bar\n"
        "  main     open the main window\n"
        "  quit     stop the running instance"_s);
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(u"command"_s, u"One of the commands above."_s, u"[command]"_s);
    const QCommandLineOption contextOption(
        {u"c"_s, u"context"_s}, u"Switch to this game first (created if needed)."_s, u"name"_s);
    const QCommandLineOption dataOption(
        u"data"_s,
        u"Keep everything in this folder: notes, settings, log (default: $FAMILIAR_DATA, "
        "else the standard folders)."_s,
        u"dir"_s);
    parser.addOption(contextOption);
    parser.addOption(dataOption);
    parser.process(app);

    const QStringList positional = parser.positionalArguments();
    if (positional.size() > 1)
        parser.showHelp(EXIT_FAILURE);
    std::optional<familiar::Command> command = familiar::Command::ShowOverlay;
    if (!positional.isEmpty()) {
        command = familiar::parseCommand(positional.first());
        if (!command) {
            std::fprintf(stderr, "Unknown command '%s'. Expected one of: %s\n",
                         qPrintable(positional.first()),
                         qPrintable(familiar::commandNames().join(u", "_s)));
            std::exit(EXIT_FAILURE);
        }
    }

    QString dataDir = parser.value(dataOption);
    if (dataDir.isEmpty())
        dataDir = qEnvironmentVariable("FAMILIAR_DATA");
#ifdef FAMILIAR_DEV_DATA_DIR
    if (dataDir.isEmpty())
        dataDir = QStringLiteral(FAMILIAR_DEV_DATA_DIR);
#endif
    return {.request = {.command = *command, .context = parser.value(contextOption)},
            .paths = familiar::resolvePaths(dataDir)};
}

} // namespace

int main(int argc, char *argv[])
{
    familiar::platform::leaveAppImageEnvironment();
    QApplication app(argc, argv);
    QApplication::setApplicationName(QLatin1StringView(familiar::kApplicationId));
    QApplication::setApplicationDisplayName(QLatin1StringView(familiar::kApplicationName));
    QApplication::setApplicationVersion(QLatin1StringView(familiar::kVersion));
    // Lets the desktop match Familiar's windows to its menu entry (and icon),
    // which it needs on Wayland; on X11 StartupWMClass does it too.
    QGuiApplication::setDesktopFileName(QLatin1StringView(familiar::kApplicationId));
    QApplication::setQuitOnLastWindowClosed(false);

    const Options options = parseCommandLine(app);
    const familiar::Paths &paths = options.paths;
    if (!QDir().mkpath(paths.dataDir)) {
        qCCritical(lcApp) << "Cannot create the data folder" << paths.dataDir;
        return EXIT_FAILURE;
    }

    if (familiar::sendToRunningInstance(paths.configDir, options.request))
        return EXIT_SUCCESS;
    const auto command = options.request.command;
    if (command == familiar::Command::Quit || command == familiar::Command::HideOverlay)
        return EXIT_SUCCESS; // nothing is running, so there is nothing to do

    // This process is the running instance: only it writes the log file.
    const QString logFile = paths.logDir + u"/familiar.log"_s;
    if (!familiar::logToFile(logFile))
        qCWarning(lcApp) << "Cannot write the log file" << logFile;
    qCInfo(lcApp).noquote() << familiar::startupSummary(paths.dataDir);
    for (const QString &line : paths.broughtOver)
        qCInfo(lcApp).noquote() << line;

    familiar::ui::theme::apply(app);
    familiar::Application instance(paths);
    if (auto listening = instance.listenForRequests(); !listening)
        qCWarning(lcApp).noquote() << listening.error();
    instance.execute(options.request);
    return QApplication::exec();
}
