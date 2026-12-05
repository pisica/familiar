#include "app/DataFolder.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace familiar {
namespace {

constexpr auto kAllEntries = QDir::AllEntries | QDir::Hidden | QDir::System
    | QDir::NoDotAndDotDot;
constexpr int kListedLeftovers = 5;

QString tr(const char *text)
{
    return QCoreApplication::translate("DataFolder", text);
}

// The path with symbolic links resolved, also for a folder that doesn't
// exist yet (resolved up to its nearest existing parent).
QString realPath(const QString &path)
{
    QFileInfo info(QDir::cleanPath(QDir(path).absolutePath()));
    QStringList missing;
    while (!info.exists() && !info.isRoot()) {
        missing.prepend(info.fileName());
        info = QFileInfo(info.absolutePath());
    }
    QString real = info.canonicalFilePath();
    for (const QString &part : missing)
        real += u'/' + part;
    return QDir::cleanPath(real);
}

bool isSameOrInside(const QString &path, const QString &folder)
{
    return path == folder || path.startsWith(folder.endsWith(u'/') ? folder : folder + u'/');
}

// Everything in `root`, as paths relative to it, each folder before what's in it.
QStringList entriesIn(const QString &root)
{
    QStringList entries;
    const QDir dir(root);
    QDirIterator it(root, kAllEntries, QDirIterator::Subdirectories);
    while (it.hasNext())
        entries << dir.relativeFilePath(it.next());
    std::ranges::sort(entries);
    return entries;
}

QByteArray contentHash(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file))
        return {};
    return hash.result();
}

bool isIdentical(const QString &original, const QString &copy)
{
    const QFileInfo a(original);
    const QFileInfo b(copy);
    if (a.isSymLink() || b.isSymLink())
        return a.isSymLink() && b.isSymLink() && a.readSymLink() == b.readSymLink();
    if (a.isDir() || b.isDir())
        return a.isDir() && b.isDir();
    if (!b.exists() || a.size() != b.size())
        return false;
    const QByteArray hash = contentHash(original);
    return !hash.isEmpty() && hash == contentHash(copy);
}

// Empties `to` again after a failed copy (or removes it, if the copy made it).
void undoCopy(const QString &to, bool existed)
{
    if (!existed) {
        QDir(to).removeRecursively();
        return;
    }
    const QDir dir(to);
    for (const QFileInfo &info : dir.entryInfoList(kAllEntries)) {
        if (info.isDir() && !info.isSymLink())
            QDir(info.filePath()).removeRecursively();
        else
            QFile::remove(info.filePath());
    }
}

} // namespace

FolderContents folderContents(const QString &path)
{
    const QDir dir(path);
    if (!dir.exists() || dir.isEmpty(kAllEntries))
        return FolderContents::Nothing;
    if (QFileInfo(dir.filePath(u"contexts"_s)).isDir())
        return FolderContents::Familiar;
    return FolderContents::Other;
}

QString dataFolderIn(const QString &chosen)
{
    const QString folder = QDir::cleanPath(QDir(chosen).absolutePath());
    if (folderContents(folder) != FolderContents::Other)
        return folder;
    return folder + u"/Familiar"_s;
}

Result<void> copyDataFolder(const QString &from, const QString &to)
{
    if (!QFileInfo(from).isDir())
        return failure(tr("The notes folder %1 doesn't exist.").arg(from));
    const QString realFrom = realPath(from);
    const QString realTo = realPath(to);
    if (isSameOrInside(realTo, realFrom) || isSameOrInside(realFrom, realTo))
        return failure(tr("The new folder can't be inside the current one, or the other way "
                          "around."));
    const bool existed = QFileInfo::exists(to);
    if (folderContents(to) != FolderContents::Nothing)
        return failure(tr("%1 isn't empty.").arg(to));
    if (!QDir().mkpath(to))
        return failure(tr("Could not create %1.").arg(to));

    const QStringList entries = entriesIn(from);
    const QDir source(from);
    const QDir target(to);
    for (const QString &entry : entries) {
        const QFileInfo info(source.filePath(entry));
        const QString copy = target.filePath(entry);
        bool copied = false;
        if (info.isSymLink())
            copied = QFile::link(info.readSymLink(), copy);
        else if (info.isDir())
            copied = QDir().mkpath(copy);
        else
            copied = QFile::copy(info.filePath(), copy);
        if (!copied) {
            undoCopy(to, existed);
            return failure(tr("Could not copy %1 to %2. Nothing was moved.")
                               .arg(info.filePath(), to));
        }
    }
    for (const QString &entry : entries) {
        if (!isIdentical(source.filePath(entry), target.filePath(entry))) {
            undoCopy(to, existed);
            return failure(tr("The copy of %1 in %2 didn't match the original. Nothing was "
                              "moved.")
                               .arg(source.filePath(entry), to));
        }
    }
    return {};
}

Result<void> removeCopiedDataFolder(const QString &from, const QString &to)
{
    QStringList entries = entriesIn(from);
    std::ranges::reverse(entries); // what's in a folder before the folder itself
    const QDir source(from);
    const QDir target(to);
    QStringList kept;
    for (const QString &entry : entries) {
        const QString path = source.filePath(entry);
        const QFileInfo info(path);
        if (info.isDir() && !info.isSymLink()) {
            QDir().rmdir(path); // only if empty
            continue;
        }
        if (!isIdentical(path, target.filePath(entry)) || !QFile::remove(path))
            kept << entry;
    }
    QDir().rmdir(from);
    if (!QFileInfo::exists(from))
        return {};

    QString list = kept.mid(0, kListedLeftovers).join(u", "_s);
    if (kept.size() > kListedLeftovers)
        list += tr(" and %1 more").arg(kept.size() - kListedLeftovers);
    return failure(kept.isEmpty()
                       ? tr("Your notes are now in %1, but the old folder %2 could not be "
                            "removed.")
                             .arg(to, from)
                       : tr("Your notes are now in %1, but some files were left in the old "
                            "folder %2: %3")
                             .arg(to, from, list));
}

} // namespace familiar
