#include "app/LogFile.h"

#include <QDir>
#include <QFileInfo>
#include <QMutexLocker>

using namespace Qt::StringLiterals;

namespace familiar {
namespace {

QString previousFile(const QString &path)
{
    return path + u".1"_s;
}

} // namespace

LogFile::LogFile(QString path, qint64 maxBytes)
    : m_path(std::move(path)),
      m_maxBytes(maxBytes),
      m_file(m_path)
{
}

bool LogFile::open()
{
    const QMutexLocker lock(&m_mutex);
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    return m_file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);
}

void LogFile::writeLine(const QString &line)
{
    const QMutexLocker lock(&m_mutex);
    if (!m_file.isOpen())
        return;
    const QByteArray bytes = line.toUtf8() + '\n';
    if (m_file.size() > 0 && m_file.size() + bytes.size() > m_maxBytes)
        rotate();
    m_file.write(bytes);
    m_file.flush();
}

void LogFile::rotate()
{
    m_file.close();
    QFile::remove(previousFile(m_path));
    QFile::rename(m_path, previousFile(m_path));
    // If the rename failed, start over in the same file rather than grow it.
    // If even that fails, the file stays closed and writeLine() stops writing.
    if (!m_file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        return;
}

} // namespace familiar
