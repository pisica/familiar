#pragma once

#include <QString>
#include <QStringList>

namespace familiar {

// Where Familiar keeps things. Normally the standard folders:
//   settings     ~/.config/familiar/settings.ini   (this computer's settings)
//   data         ~/.local/share/familiar           (the notes; can be moved)
//   state        ~/.local/state/familiar           (running tools, the log)
// The data folder can be moved in Settings; where it is is in settings.ini.
//
// When the data folder is given instead (--data, FAMILIAR_DATA, dev builds),
// everything is kept inside it, so such a run never touches the real ones:
// settings.ini and running.json in it, the log in "logs" inside it.
struct Paths {
    QString dataDir;
    QString configDir; // holds settings.ini; also names the running instance
    QString stateDir;
    QString logDir;
    bool dataDirFixed = false; // given on start: can't be moved in Settings
    // What resolvePaths() brought over from an earlier version's layout, to
    // log once the log file is open.
    QStringList broughtOver;

    [[nodiscard]] QString settingsFile() const { return configDir + u"/settings.ini"; }
};

// The standard data folder, ~/.local/share/familiar.
[[nodiscard]] QString defaultDataDir();

// Works out the folders. `givenDataDir` is the data folder given on start, or
// empty for the standard folders. Brings over settings.ini and running.json
// from the data folder, where earlier versions kept them.
[[nodiscard]] Paths resolvePaths(const QString &givenDataDir);

} // namespace familiar
