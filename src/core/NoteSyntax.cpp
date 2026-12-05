#include "core/NoteSyntax.h"

#include <QRegularExpression>

using namespace Qt::StringLiterals;

namespace familiar::syntax {
namespace {

const QRegularExpression &tagPattern()
{
    static const QRegularExpression re(u"(?<![\\w#])#(\\p{L}[\\p{L}\\p{N}_-]*)"_s,
                                       QRegularExpression::UseUnicodePropertiesOption);
    return re;
}

const QRegularExpression &checklistPattern()
{
    static const QRegularExpression re(u"^\\s*[-*]\\s+\\[([ xX])\\]\\s?(.*)$"_s);
    return re;
}

QString withoutTrailingHyphens(QString tag)
{
    while (tag.endsWith(u'-'))
        tag.chop(1);
    return tag;
}

} // namespace

ParsedNote parseNote(const QString &input)
{
    ParsedNote note;
    QStringList seenSlugs;
    for (auto it = tagPattern().globalMatch(input); it.hasNext();) {
        const QString tag = withoutTrailingHyphens(it.next().captured(1));
        const QString slug = slugForTag(tag);
        if (!seenSlugs.contains(slug)) {
            seenSlugs << slug;
            note.tags << tag;
        }
    }
    QString text = input;
    text.remove(tagPattern());
    note.text = text.simplified();
    return note;
}

QString slugForTag(const QString &tag)
{
    return tag.toLower();
}

bool isValidTag(const QString &name)
{
    static const QRegularExpression re(u"^\\p{L}[\\p{L}\\p{N}_-]*$"_s,
                                       QRegularExpression::UseUnicodePropertiesOption);
    return re.match(name).hasMatch() && !name.endsWith(u'-');
}

QString sanitizeContextName(const QString &name)
{
    static const QString forbidden = u"/\\:*?\"<>|"_s;
    QString out;
    out.reserve(name.size());
    for (const QChar c : name) {
        if (c.category() != QChar::Other_Control && !forbidden.contains(c))
            out += c;
    }
    out = out.simplified();
    while (out.startsWith(u'.'))
        out.remove(0, 1);
    return out.trimmed();
}

std::optional<ChecklistLine> parseChecklistLine(const QString &line)
{
    const QRegularExpressionMatch m = checklistPattern().match(line);
    if (!m.hasMatch())
        return std::nullopt;
    return ChecklistLine{
        .done = m.captured(1) != u" "_s,
        .text = m.captured(2).trimmed(),
        .markerPosition = m.capturedStart(1),
    };
}

std::optional<QString> parseHeader(const QString &line)
{
    if (!line.startsWith(u"# "_s))
        return std::nullopt;
    return line.mid(2).trimmed();
}

QRegularExpression searchPattern(const QString &query)
{
    const QString needle = query.simplified();
    if (needle.isEmpty())
        return QRegularExpression(u"(?!)"_s); // matches nothing
    const QString marks = u"[*_`~]*"_s;
    QString pattern;
    for (const QChar c : needle) {
        if (!pattern.isEmpty())
            pattern += marks;
        pattern += c == u' ' ? u"[ \\t\\x{00a0}]+"_s : QRegularExpression::escape(QString(c));
    }
    return QRegularExpression(pattern,
                              QRegularExpression::CaseInsensitiveOption
                                  | QRegularExpression::UseUnicodePropertiesOption);
}

} // namespace familiar::syntax
