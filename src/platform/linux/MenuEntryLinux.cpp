// The menu entry is a freedesktop.org desktop entry in the user's
// applications folder (~/.local/share/applications/familiar.desktop), with
// the icon saved next to the user's other icons. Desktops pick it up without
// further steps. Format: https://specifications.freedesktop.org/desktop-entry-spec/
#include "platform/MenuEntry.h"

#include "platform/AppImage.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace familiar::platform {
namespace {

constexpr auto kProgramKey = "X-Familiar-Program="_L1;

QString tr(const char *text)
{
    return QCoreApplication::translate("MenuEntry", text);
}

QString entryPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation)
        + u"/familiar.desktop"_s;
}

// The user's icon theme folder: the desktop looks the icon up by name there,
// in the size that fits.
QString iconThemeDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
        + u"/icons/hicolor"_s;
}

QString iconPath(const QSize &size)
{
    return iconThemeDir() + u"/%1x%2/apps/familiar.png"_s.arg(size.width()).arg(size.height());
}

// A value of the "string" type: backslashes are escaped.
QString escapeValue(QString value)
{
    return value.replace(u"\\"_s, u"\\\\"_s);
}

QString unescapeValue(const QString &value)
{
    QString result;
    for (qsizetype i = 0; i < value.size(); ++i) {
        if (value[i] == u'\\' && i + 1 < value.size()) {
            const QChar next = value[++i];
            result += next == u's' ? u' ' : next;
        } else {
            result += value[i];
        }
    }
    return result;
}

// One argument of the Exec key: quoted, with the characters that are special
// inside quotes escaped, and "%" doubled (it introduces field codes).
QString execArgument(const QString &argument)
{
    QString quoted = u"\""_s;
    for (const QChar c : argument) {
        if (c == u'"' || c == u'`' || c == u'$' || c == u'\\')
            quoted += u'\\';
        quoted += c == u'%' ? u"%%"_s : QString(c);
    }
    return quoted + u'"';
}

QString execValue(const QString &program)
{
    // GLib (GNOME, Cinnamon...) looks for the program before turning "%%"
    // back into "%", so it can't find one with "%" in its path; started
    // through `env`, that path is an ordinary argument, which works.
    return program.contains(u'%') ? u"env "_s + execArgument(program) : execArgument(program);
}

Result<void> save(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        return failure(tr("Could not write %1: %2").arg(path, file.errorString()));
    return {};
}

} // namespace

bool canAddMenuEntry()
{
    return true;
}

QString currentProgram()
{
    // From an AppImage, applicationFilePath() is a file inside the
    // temporarily mounted image, which is gone once Familiar quits.
    const QString appImage = appImagePath();
    return appImage.isEmpty() ? QCoreApplication::applicationFilePath() : appImage;
}

bool hasMenuEntry()
{
    return QFileInfo::exists(entryPath());
}

QString menuEntryProgram()
{
    QFile file(entryPath());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    while (!file.atEnd()) {
        const QString line = QString::fromUtf8(file.readLine()).chopped(1);
        if (line.startsWith(kProgramKey))
            return unescapeValue(line.mid(kProgramKey.size()));
    }
    return {};
}

Result<void> addMenuEntry(const QString &program, const QList<QImage> &icons)
{
    if (program.contains(u'\n') || program.contains(u'\r'))
        return failure(tr("The program's path contains a line break, which a menu entry "
                          "cannot hold. Move or rename the program and try again."));

    for (const QImage &icon : icons) {
        QByteArray png;
        QBuffer pngBuffer(&png);
        if (icon.isNull() || !pngBuffer.open(QIODevice::WriteOnly) || !icon.save(&pngBuffer, "PNG"))
            return failure(tr("Could not create the menu entry's icon."));
        if (auto saved = save(iconPath(icon.size()), png); !saved)
            return saved;
    }

    const QString entry = u"[Desktop Entry]\n"
                          u"Type=Application\n"
                          u"Name=Familiar\n"
                          u"GenericName=Game companion\n"
                          u"Comment=Notes, a checklist and tools for the game you're playing\n"
                          u"Exec=%1\n"
                          u"Icon=familiar\n"
                          u"Terminal=false\n"
                          u"Categories=Utility;\n"
                          u"StartupWMClass=familiar\n"
                          u"%2%3\n"_s.arg(escapeValue(execValue(program)), kProgramKey,
                                          escapeValue(program));
    return save(entryPath(), entry.toUtf8());
}

Result<void> removeMenuEntry()
{
    // Every size, including any an earlier version saved.
    const QDir themeDir(iconThemeDir());
    for (const QString &sizeDir : themeDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        QFile::remove(themeDir.filePath(sizeDir + u"/apps/familiar.png"_s));
    if (hasMenuEntry() && !QFile::remove(entryPath()))
        return failure(tr("Could not remove %1.").arg(entryPath()));
    return {};
}

Result<bool> followMovedProgram(const QString &program, const QList<QImage> &icons)
{
    if (!hasMenuEntry())
        return false;
    const QString current = menuEntryProgram();
    if (current == program || (!current.isEmpty() && QFileInfo::exists(current)))
        return false;
    if (auto added = addMenuEntry(program, icons); !added)
        return std::unexpected(added.error());
    return true;
}

} // namespace familiar::platform
