#pragma once

#include <QFile>
#include <QMutex>
#include <QString>

namespace familiar {

// A log file that never grows past about `maxBytes`: when a line would take it
// over, it becomes "<file>.1" (replacing the previous one) and a new file
// starts. So there are at most two files, about 2 × maxBytes in all.
// Lines are written to disk at once, so a crash loses none. Thread-safe.
class LogFile final {
public:
    static constexpr qint64 kDefaultMaxBytes = 1024 * 1024;

    explicit LogFile(QString path, qint64 maxBytes = kDefaultMaxBytes);

    // Creates the folder if needed and opens the file for appending. Fails
    // (and writeLine() does nothing) if the file can't be written.
    [[nodiscard]] bool open();
    void writeLine(const QString &line);

    [[nodiscard]] QString path() const { return m_path; }

private:
    void rotate();

    QString m_path;
    qint64 m_maxBytes;
    QFile m_file;
    QMutex m_mutex;
};

} // namespace familiar
