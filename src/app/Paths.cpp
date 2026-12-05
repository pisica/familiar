#include "app/Paths.h"

#include "app/Settings.h"
#include "Version.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace familiar {
namespace {

QString standardFolder(QStandardPaths::StandardLocation location)
{
    return QStandardPaths::writableLocation(location) + u'/'
        + QLatin1StringView(kApplicationId);
}

// Moves a file that an earlier version kept in the data folder, unless the
// new place already has one. Says what happened, if anything.
void bringOver(const QString &from, const QString &to, QStringList &report)
{
    if (!QFileInfo::exists(from) || QFileInfo::exists(to))
        return;
    QDir().mkpath(QFileInfo(to).absolutePath());
    if (QFile::rename(from, to) || (QFile::copy(from, to) && QFile::remove(from)))
        report << u"Moved %1 to %2"_s.arg(from, to);
    else
        report << u"Could not move %1 to %2"_s.arg(from, to);
}

} // namespace

QString defaultDataDir()
{
    return standardFolder(QStandardPaths::GenericDataLocation);
}

Paths resolvePaths(const QString &givenDataDir)
{
    if (!givenDataDir.isEmpty()) {
        const QString dir = QDir(givenDataDir).absolutePath();
        return {.dataDir = dir,
                .configDir = dir,
                .stateDir = dir,
                .logDir = dir + u"/logs"_s,
                .dataDirFixed = true,
                .broughtOver = {}};
    }

    Paths paths;
    paths.configDir = standardFolder(QStandardPaths::GenericConfigLocation);
    paths.stateDir = standardFolder(QStandardPaths::GenericStateLocation);
    paths.logDir = paths.stateDir;

    bringOver(defaultDataDir() + u"/settings.ini"_s, paths.settingsFile(), paths.broughtOver);
    bringOver(defaultDataDir() + u"/running.json"_s, paths.stateDir + u"/running.json"_s,
              paths.broughtOver);

    const QString chosen = Settings(paths.settingsFile()).dataFolder();
    paths.dataDir = chosen.isEmpty() ? defaultDataDir() : QDir(chosen).absolutePath();
    return paths;
}

} // namespace familiar
