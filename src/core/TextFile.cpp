#include "core/TextFile.h"

#include <QCoreApplication>
#include <QFile>
#include <QSaveFile>

using namespace Qt::StringLiterals;

namespace familiar::textfile {
namespace {

QString writeError(const QString &path, const QString &reason)
{
    return QCoreApplication::translate("familiar::textfile", "Cannot write %1: %2")
        .arg(path, reason);
}

} // namespace

QString read(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return QString::fromUtf8(file.readAll());
}

QStringList readLines(const QString &path)
{
    QStringList lines = read(path).split(u'\n');
    if (!lines.isEmpty() && lines.last().isEmpty())
        lines.removeLast();
    return lines;
}

Result<> write(const QString &path, const QString &text)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return failure(writeError(path, file.errorString()));
    QString out = text;
    if (!out.isEmpty() && !out.endsWith(u'\n'))
        out += u'\n';
    const QByteArray bytes = out.toUtf8();
    if (file.write(bytes) != bytes.size() || !file.commit())
        return failure(writeError(path, file.errorString()));
    return {};
}

Result<> writeLines(const QString &path, const QStringList &lines)
{
    return write(path, lines.join(u'\n'));
}

Result<> appendLine(const QString &path, const QString &line, const QString &header)
{
    QFile file(path);
    const bool existed = file.exists();

    // Never glue the new line onto a last line that has no newline (hand-edited files).
    bool needsLeadingNewline = false;
    if (existed && file.size() > 0) {
        if (!file.open(QIODevice::ReadOnly))
            return failure(writeError(path, file.errorString()));
        file.seek(file.size() - 1);
        needsLeadingNewline = file.read(1) != "\n";
        file.close();
    }

    if (!file.open(QIODevice::WriteOnly | QIODevice::Append))
        return failure(writeError(path, file.errorString()));
    QByteArray out;
    if (!existed)
        out += header.toUtf8() + "\n\n";
    else if (needsLeadingNewline)
        out += '\n';
    out += line.toUtf8() + '\n';
    if (file.write(out) != out.size())
        return failure(writeError(path, file.errorString()));
    return {};
}

} // namespace familiar::textfile
