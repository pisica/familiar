#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QTimer>

namespace familiar {

// Reports changes to a context's files, whoever made them: Familiar itself, a
// text editor, a sync tool. Bursts of changes are coalesced into one signal.
class ContextWatcher final : public QObject {
    Q_OBJECT

public:
    explicit ContextWatcher(QObject *parent = nullptr);

    // Watches `directory` and every file in it matching `nameFilters` (e.g. "*.md"),
    // including files created later. An empty directory stops watching.
    void watch(const QString &directory, const QStringList &nameFilters);

signals:
    void changed();

private:
    void onChange();
    void rearm();

    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
    QString m_directory;
    QStringList m_nameFilters;
};

} // namespace familiar
