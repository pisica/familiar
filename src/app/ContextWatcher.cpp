#include "app/ContextWatcher.h"

#include <QDir>

namespace familiar {
namespace {
constexpr int kDebounceMs = 100;
} // namespace

ContextWatcher::ContextWatcher(QObject *parent) : QObject(parent)
{
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(kDebounceMs);
    connect(&m_debounce, &QTimer::timeout, this, [this] {
        rearm();
        emit changed();
    });
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &ContextWatcher::onChange);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &ContextWatcher::onChange);
}

void ContextWatcher::watch(const QString &directory, const QStringList &nameFilters)
{
    m_directory = directory;
    m_nameFilters = nameFilters;
    rearm();
}

void ContextWatcher::onChange()
{
    m_debounce.start();
}

void ContextWatcher::rearm()
{
    // Editors often save by replacing the file, which drops it from the watcher,
    // and new files appear: re-scan and re-add everything after each change.
    if (const QStringList paths = m_watcher.files() + m_watcher.directories(); !paths.isEmpty())
        m_watcher.removePaths(paths);
    if (m_directory.isEmpty())
        return;
    m_watcher.addPath(m_directory);
    const QDir dir(m_directory);
    const QStringList files = dir.entryList(m_nameFilters, QDir::Files);
    if (!files.isEmpty()) {
        QStringList paths;
        paths.reserve(files.size());
        for (const QString &file : files)
            paths << dir.filePath(file);
        m_watcher.addPaths(paths);
    }
}

} // namespace familiar
