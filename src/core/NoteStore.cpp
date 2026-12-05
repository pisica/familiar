#include "core/NoteStore.h"

#include "core/NoteSyntax.h"
#include "core/TextFile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace familiar {
namespace {

const QString kCurrentStateHeader = u"# Now"_s;
const QString kMarkdownSuffix = u".md"_s;

// Index of the "# Title" line if it is the first non-empty line, else -1.
qsizetype headerIndex(const QStringList &lines)
{
    for (qsizetype i = 0; i < lines.size(); ++i) {
        if (lines[i].trimmed().isEmpty())
            continue;
        return syntax::parseHeader(lines[i]) ? i : -1;
    }
    return -1;
}

QString titleFromFile(const QString &path, const QString &fallback)
{
    const QStringList lines = textfile::readLines(path);
    const qsizetype h = headerIndex(lines);
    return h >= 0 ? *syntax::parseHeader(lines[h]) : fallback;
}

// Item text as stored: one line, without surrounding spaces.
QString oneLine(QString text)
{
    text.replace(u"\r\n"_s, u" "_s);
    text.replace(u'\r', u' ');
    text.replace(u'\n', u' ');
    return text.trimmed();
}

bool isNoteLine(const QString &line)
{
    const QString t = line.trimmed();
    return t.startsWith(u"- "_s) || t.startsWith(u"* "_s);
}

constexpr qsizetype kSnippetBefore = 30;
constexpr qsizetype kSnippetAfter = 60;

// A page line as it reads: without list markers, checkboxes, heading marks,
// emphasis marks or table pipes.
QString readableLine(const QString &line)
{
    static const QRegularExpression kLeadingMarks(
        u"^\\s*(#{1,6}\\s+|[-*+]\\s+(\\[[ xX]\\]\\s+)?|\\d+[.)]\\s+)"_s);
    static const QRegularExpression kEmphasis(u"\\*\\*|__|`"_s);
    QString text = line;
    text.remove(kLeadingMarks);
    text.remove(kEmphasis);
    if (text.trimmed().startsWith(u'|')) {
        QStringList cells = text.split(u'|', Qt::SkipEmptyParts);
        for (QString &cell : cells)
            cell = cell.trimmed();
        cells.removeAll(QString());
        text = cells.join(u" · "_s);
    }
    return text.simplified();
}

// The line around `position` in `text`, readable and cut to a short window
// around the match.
QString snippetAround(const QString &text, qsizetype position, const QRegularExpression &pattern)
{
    const qsizetype lineStart = text.lastIndexOf(u'\n', position) + 1;
    qsizetype lineEnd = text.indexOf(u'\n', position);
    if (lineEnd < 0)
        lineEnd = text.size();
    QString line = readableLine(text.mid(lineStart, lineEnd - lineStart));
    QRegularExpressionMatch found = pattern.match(line);
    if (!found.hasMatch()) { // the match needs Markdown marks: show the line as written
        line = text.mid(lineStart, lineEnd - lineStart).simplified();
        found = pattern.match(line);
    }
    const qsizetype at = found.hasMatch() ? found.capturedStart() : 0;
    const qsizetype length = found.hasMatch() ? found.capturedLength() : 0;
    const qsizetype start = std::max<qsizetype>(0, at - kSnippetBefore);
    const qsizetype end = std::min(line.size(), at + length + kSnippetAfter);
    QString snippet = line.mid(start, end - start).trimmed();
    if (start > 0)
        snippet.prepend(u'…');
    if (end < line.size())
        snippet.append(u'…');
    return snippet;
}

QString invalidTagMessage()
{
    return NoteStore::tr("A page name must start with a letter and may contain letters, "
                         "digits, '-' and '_'.");
}

} // namespace

NoteStore::NoteStore(const QString &rootDir) : m_root(QDir::cleanPath(rootDir)) { }

// --- Layout -------------------------------------------------------------------

QString NoteStore::contextsDir() const
{
    return m_root + u"/contexts"_s;
}

QString NoteStore::contextDir(const QString &context) const
{
    return contextsDir() + u'/' + context;
}

QString NoteStore::pageFile(const QString &context, const QString &slug) const
{
    return contextDir(context) + u'/' + slug + kMarkdownSuffix;
}

QString NoteStore::currentStateFile(const QString &context) const
{
    return pageFile(context, kCurrentStateSlug);
}

// --- Game contexts ------------------------------------------------------------

QStringList NoteStore::contexts() const
{
    return QDir(contextsDir())
        .entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase);
}

bool NoteStore::hasContext(const QString &context) const
{
    return !context.isEmpty() && QFileInfo(contextDir(context)).isDir();
}

std::optional<QString> NoteStore::findContext(const QString &name) const
{
    const QString clean = syntax::sanitizeContextName(name);
    if (clean.isEmpty())
        return std::nullopt;
    for (const QString &context : contexts()) {
        if (context.compare(clean, Qt::CaseInsensitive) == 0)
            return context;
    }
    return std::nullopt;
}

Result<QString> NoteStore::createContext(const QString &name)
{
    const QString clean = syntax::sanitizeContextName(name);
    if (clean.isEmpty())
        return failure(tr("“%1” can't be used as a game name.").arg(name));
    if (const std::optional<QString> existing = findContext(clean))
        return failure(tr("A game named “%1” already exists.").arg(*existing));
    if (!QDir().mkpath(contextDir(clean)))
        return failure(tr("Cannot create %1.").arg(contextDir(clean)));
    return clean;
}

Result<QString> NoteStore::renameContext(const QString &context, const QString &newName)
{
    if (auto ok = requireContext(context); !ok)
        return std::unexpected(ok.error());
    const QString clean = syntax::sanitizeContextName(newName);
    if (clean.isEmpty())
        return failure(tr("“%1” can't be used as a game name.").arg(newName));
    if (clean == context)
        return clean;

    QDir dir(contextsDir());
    const bool onlyCaseChanged = clean.compare(context, Qt::CaseInsensitive) == 0;
    if (onlyCaseChanged) {
        // Go through a temporary name so this also works on case-insensitive file systems.
        const QString temporary = context + u".renaming"_s;
        if (!dir.rename(context, temporary) || !dir.rename(temporary, clean))
            return failure(tr("Cannot rename “%1”.").arg(context));
        return clean;
    }
    if (const std::optional<QString> existing = findContext(clean))
        return failure(tr("A game named “%1” already exists.").arg(*existing));
    if (!dir.rename(context, clean))
        return failure(tr("Cannot rename “%1”.").arg(context));
    return clean;
}

Result<> NoteStore::deleteContext(const QString &context)
{
    if (auto ok = requireContext(context); !ok)
        return ok;
    return moveToTrash(contextDir(context));
}

// --- Current state ------------------------------------------------------------

QList<NowItem> NoteStore::currentState(const QString &context) const
{
    QList<NowItem> items;
    const QStringList lines = textfile::readLines(currentStateFile(context));
    for (qsizetype i = 0; i < lines.size(); ++i) {
        if (const auto item = syntax::parseChecklistLine(lines[i]))
            items.append({.line = int(i), .done = item->done, .text = item->text});
    }
    return items;
}

int NoteStore::openItemCount(const QString &context) const
{
    int open = 0;
    for (const NowItem &item : currentState(context))
        open += item.done ? 0 : 1;
    return open;
}

Result<QStringList> NoteStore::linesWithItem(const QString &context, const NowItem &item) const
{
    if (auto ok = requireContext(context); !ok)
        return std::unexpected(ok.error());
    QStringList lines = textfile::readLines(currentStateFile(context));
    if (item.line < 0 || item.line >= lines.size())
        return failure(tr("That item no longer exists."));
    const auto parsed = syntax::parseChecklistLine(lines[item.line]);
    if (!parsed || parsed->text != item.text)
        return failure(tr("That item was changed elsewhere; try again."));
    return lines;
}

Result<> NoteStore::setItemDone(const QString &context, const NowItem &item, bool done)
{
    Result<QStringList> lines = linesWithItem(context, item);
    if (!lines)
        return std::unexpected(lines.error());
    QString &line = (*lines)[item.line];
    line[syntax::parseChecklistLine(line)->markerPosition] = done ? u'x' : u' ';
    return textfile::writeLines(currentStateFile(context), *lines);
}

Result<> NoteStore::addItem(const QString &context, const QString &text)
{
    if (auto ok = requireContext(context); !ok)
        return ok;
    const QString clean = oneLine(text);
    if (clean.isEmpty())
        return failure(tr("The item is empty."));
    return textfile::appendLine(currentStateFile(context), u"- [ ] "_s + clean,
                                kCurrentStateHeader);
}

Result<> NoteStore::setItemText(const QString &context, const NowItem &item, const QString &text)
{
    const QString clean = oneLine(text);
    if (clean.isEmpty())
        return failure(tr("An item can't be empty."));
    Result<QStringList> lines = linesWithItem(context, item);
    if (!lines)
        return std::unexpected(lines.error());
    QString &line = (*lines)[item.line];
    // Keep the indent, list marker and checkbox as they are: "- [x] ".
    const qsizetype textStart = syntax::parseChecklistLine(line)->markerPosition + 2;
    line = line.left(textStart) + u' ' + clean;
    return textfile::writeLines(currentStateFile(context), *lines);
}

Result<> NoteStore::deleteItem(const QString &context, const NowItem &item)
{
    Result<QStringList> lines = linesWithItem(context, item);
    if (!lines)
        return std::unexpected(lines.error());
    lines->removeAt(item.line);
    return textfile::writeLines(currentStateFile(context), *lines);
}

int NoteStore::unreadableLineCount(const QString &context) const
{
    const QStringList lines = textfile::readLines(currentStateFile(context));
    const qsizetype header = headerIndex(lines);
    int count = 0;
    for (qsizetype i = 0; i < lines.size(); ++i) {
        if (i != header && !lines[i].trimmed().isEmpty() && !syntax::parseChecklistLine(lines[i]))
            ++count;
    }
    return count;
}

Result<int> NoteStore::clearDoneItems(const QString &context)
{
    const QString path = currentStateFile(context);
    QStringList kept;
    int removed = 0;
    for (const QString &line : textfile::readLines(path)) {
        const auto item = syntax::parseChecklistLine(line);
        if (item && item->done)
            ++removed;
        else
            kept << line;
    }
    if (removed > 0) {
        if (auto ok = textfile::writeLines(path, kept); !ok)
            return std::unexpected(ok.error());
    }
    return removed;
}

// --- Pages --------------------------------------------------------------------

QList<PageInfo> NoteStore::pages(const QString &context) const
{
    QList<PageInfo> result;
    const QFileInfoList files = QDir(contextDir(context))
                                    .entryInfoList({u"*"_s + kMarkdownSuffix}, QDir::Files,
                                                   QDir::Name | QDir::IgnoreCase);
    for (const QFileInfo &file : files) {
        const QString slug = file.completeBaseName();
        if (slug == kCurrentStateSlug)
            continue;
        const QStringList lines = textfile::readLines(file.filePath());
        const qsizetype h = headerIndex(lines);
        PageInfo page;
        page.slug = slug;
        page.title = h >= 0 ? *syntax::parseHeader(lines[h]) : slug;
        page.noteCount = int(std::count_if(lines.cbegin(), lines.cend(), isNoteLine));
        page.modified = file.lastModified();
        result.append(page);
    }
    return result;
}

QString NoteStore::pageTitle(const QString &context, const QString &slug) const
{
    if (slug == kCurrentStateSlug)
        return tr("Current state");
    return titleFromFile(pageFile(context, slug), slug);
}

QString NoteStore::readPage(const QString &context, const QString &slug) const
{
    return textfile::read(pageFile(context, slug));
}

Result<> NoteStore::writePage(const QString &context, const QString &slug, const QString &text)
{
    if (auto ok = requireContext(context); !ok)
        return ok;
    return textfile::write(pageFile(context, slug), text);
}

QList<PageMatch> NoteStore::searchPages(const QString &context, const QString &query) const
{
    QList<PageMatch> result;
    if (query.trimmed().isEmpty())
        return result;
    const QRegularExpression pattern = syntax::searchPattern(query);

    QStringList slugs{kCurrentStateSlug};
    for (const PageInfo &page : pages(context))
        slugs << page.slug;

    for (const QString &slug : slugs) {
        const QString text = readPage(context, slug);
        PageMatch match;
        match.slug = slug;
        match.title = pageTitle(context, slug);

        // The "# Title" line counts as the title, not as text to show.
        const QStringList lines = text.split(u'\n');
        const qsizetype h = headerIndex(lines);
        qsizetype bodyStart = 0;
        for (qsizetype i = 0; i <= h; ++i)
            bodyStart += lines[i].size() + 1;

        for (auto it = pattern.globalMatch(text, bodyStart); it.hasNext();) {
            const QRegularExpressionMatch found = it.next();
            if (match.count++ == 0)
                match.snippet = snippetAround(text, found.capturedStart(), pattern);
        }
        for (auto it = pattern.globalMatch(match.title); it.hasNext(); it.next())
            ++match.count;
        if (match.count > 0)
            result.append(match);
    }
    std::stable_sort(result.begin(), result.end(),
                     [](const PageMatch &a, const PageMatch &b) { return a.count > b.count; });
    return result;
}

Result<QString> NoteStore::createPage(const QString &context, const QString &title)
{
    if (!syntax::isValidTag(title))
        return failure(invalidTagMessage());
    const QString slug = syntax::slugForTag(title);
    if (QFileInfo::exists(pageFile(context, slug)))
        return failure(tr("A page named “%1” already exists.").arg(title));
    if (auto ok = writePage(context, slug, u"# "_s + title + u"\n\n"_s); !ok)
        return std::unexpected(ok.error());
    return slug;
}

Result<QString> NoteStore::renamePage(const QString &context, const QString &slug,
                                      const QString &newTitle)
{
    if (slug == kCurrentStateSlug)
        return failure(tr("The current state can't be renamed."));
    if (!syntax::isValidTag(newTitle))
        return failure(invalidTagMessage());

    const QString oldPath = pageFile(context, slug);
    const QString newSlug = syntax::slugForTag(newTitle);
    const QString newPath = pageFile(context, newSlug);
    if (newSlug != slug && QFileInfo::exists(newPath))
        return failure(
            tr("A page named “%1” already exists. Use Merge to combine them.").arg(newTitle));

    QStringList lines = textfile::read(oldPath).split(u'\n');
    const qsizetype h = headerIndex(lines);
    if (h >= 0)
        lines[h] = u"# "_s + newTitle;
    else
        lines = QStringList{u"# "_s + newTitle, QString()} + lines;

    if (auto ok = textfile::writeLines(newPath, lines); !ok)
        return std::unexpected(ok.error());
    if (newSlug != slug && !QFile::remove(oldPath))
        return failure(tr("Cannot remove %1.").arg(oldPath));
    return newSlug;
}

Result<> NoteStore::mergePage(const QString &context, const QString &fromSlug,
                              const QString &intoSlug)
{
    if (fromSlug == intoSlug)
        return failure(tr("A page can't be merged into itself."));
    if (fromSlug == kCurrentStateSlug)
        return failure(tr("The current state can't be merged into a page."));
    const QString fromPath = pageFile(context, fromSlug);
    const QString intoPath = pageFile(context, intoSlug);
    if (!QFileInfo::exists(fromPath) || !QFileInfo::exists(intoPath))
        return failure(tr("That page no longer exists."));

    QStringList body = textfile::read(fromPath).split(u'\n');
    if (const qsizetype h = headerIndex(body); h >= 0)
        body = body.mid(h + 1);
    while (!body.isEmpty() && body.first().trimmed().isEmpty())
        body.removeFirst();
    while (!body.isEmpty() && body.last().trimmed().isEmpty())
        body.removeLast();

    if (!body.isEmpty()) {
        QString target = textfile::read(intoPath);
        if (!target.isEmpty() && !target.endsWith(u'\n'))
            target += u'\n';
        if (auto ok = textfile::write(intoPath, target + body.join(u'\n')); !ok)
            return ok;
    }
    return moveToTrash(fromPath);
}

Result<> NoteStore::deletePage(const QString &context, const QString &slug)
{
    if (slug == kCurrentStateSlug)
        return failure(tr("The current state can't be deleted."));
    return moveToTrash(pageFile(context, slug));
}

// --- Quick notes --------------------------------------------------------------

Result<AddedNote> NoteStore::addNote(const QString &context, const QString &input)
{
    if (auto ok = requireContext(context); !ok)
        return std::unexpected(ok.error());
    const syntax::ParsedNote note = syntax::parseNote(input);
    if (note.text.isEmpty())
        return failure(tr("The note is empty."));

    AddedNote added;
    if (note.tags.isEmpty()) {
        if (auto ok = textfile::appendLine(currentStateFile(context), u"- [ ] "_s + note.text,
                                           kCurrentStateHeader);
            !ok)
            return std::unexpected(ok.error());
        return added;
    }

    for (const QString &tag : note.tags) {
        const QString path = pageFile(context, syntax::slugForTag(tag));
        const bool existed = QFileInfo::exists(path);
        if (auto ok = textfile::appendLine(path, u"- "_s + note.text, u"# "_s + tag); !ok)
            return std::unexpected(ok.error());
        const QString title = existed ? titleFromFile(path, tag) : tag;
        added.pages << title;
        if (!existed)
            added.createdPages << title;
    }
    return added;
}

// --- Helpers ------------------------------------------------------------------

Result<> NoteStore::requireContext(const QString &context) const
{
    if (context.isEmpty())
        return failure(tr("No game is selected."));
    if (!hasContext(context))
        return failure(tr("The game “%1” no longer exists.").arg(context));
    return {};
}

Result<> NoteStore::moveToTrash(const QString &path)
{
    if (!QFileInfo::exists(path))
        return failure(tr("%1 does not exist.").arg(path));
    if (m_trashMode == TrashMode::System && QFile::moveToTrash(path))
        return {};

    const QString trashDir = m_root + u"/.trash"_s;
    QDir().mkpath(trashDir);
    const QString target = trashDir + u'/'
        + QDateTime::currentDateTime().toString(u"yyyyMMdd-hhmmss-"_s) + QFileInfo(path).fileName();
    if (QDir().rename(path, target))
        return {};
    return failure(tr("Cannot delete %1.").arg(path));
}

} // namespace familiar
