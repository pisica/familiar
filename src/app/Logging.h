#pragma once

#include <QLoggingCategory>
#include <QString>

// Familiar's log categories. Info and above are logged by default; enable
// more with e.g. QT_LOGGING_RULES="familiar.*.debug=true", or the same rule
// in ~/.config/QtProject/qtlogging.ini.
Q_DECLARE_LOGGING_CATEGORY(lcApp)
Q_DECLARE_LOGGING_CATEGORY(lcIpc)
Q_DECLARE_LOGGING_CATEGORY(lcTools)
Q_DECLARE_LOGGING_CATEGORY(lcHotkeys)
Q_DECLARE_LOGGING_CATEGORY(lcUi) // errors shown to the user

namespace familiar {

// From now on, every log message (Familiar's and Qt's own) is also written to
// `path`, one line each: time, level, category, message. Messages still go to
// the terminal as before. The file is kept to about 2 MB (see LogFile).
// Returns false if the file can't be written; logging then stays terminal-only.
bool logToFile(const QString &path);

// The first line logged at startup: versions, system and data folder, the
// basics for making sense of a log.
[[nodiscard]] QString startupSummary(const QString &dataDir);

// A log message as one line of the log file.
[[nodiscard]] QString formatLogLine(QtMsgType type, const char *category, const QString &message);

} // namespace familiar
