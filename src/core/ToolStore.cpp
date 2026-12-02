#include "core/ToolStore.h"

#include "core/NoteStore.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QUuid>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace familiar {
namespace {
const QString kToolsKey = u"tools"_s;
} // namespace

ToolStore::ToolStore(const NoteStore &notes) : m_notes(notes) { }

QString ToolStore::toolsFile(const QString &context) const
{
    return m_notes.contextDir(context) + u"/tools.json"_s;
}

Result<QList<Tool>> ToolStore::load(const QString &context) const
{
    QFile file(toolsFile(context));
    if (!file.exists())
        return QList<Tool>{};
    if (!file.open(QIODevice::ReadOnly))
        return failure(tr("Cannot read %1: %2").arg(file.fileName(), file.errorString()));

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject())
        return failure(tr("%1 is not valid: %2").arg(file.fileName(), parseError.errorString()));

    QList<Tool> tools;
    const QJsonArray array = doc.object()[kToolsKey].toArray();
    tools.reserve(array.size());
    for (const QJsonValue &value : array)
        tools.append(Tool::fromJson(value.toObject()));
    return tools;
}

Result<> ToolStore::save(const QString &context, const QList<Tool> &tools) const
{
    if (!m_notes.hasContext(context))
        return failure(tr("The game “%1” no longer exists.").arg(context));

    QJsonArray array;
    for (const Tool &tool : tools)
        array.append(tool.toJson());
    const QByteArray bytes =
        QJsonDocument(QJsonObject{{kToolsKey, array}}).toJson(QJsonDocument::Indented);

    QSaveFile file(toolsFile(context));
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        return failure(tr("Cannot write %1: %2").arg(file.fileName(), file.errorString()));
    return {};
}

Result<Tool> ToolStore::upsert(const QString &context, Tool tool) const
{
    Result<QList<Tool>> tools = load(context);
    if (!tools)
        return std::unexpected(tools.error());

    if (tool.id.isEmpty())
        tool.id = QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);

    const auto existing = std::find_if(tools->begin(), tools->end(),
                                       [&](const Tool &t) { return t.id == tool.id; });
    if (existing != tools->end())
        *existing = tool;
    else
        tools->append(tool);

    if (auto ok = save(context, *tools); !ok)
        return std::unexpected(ok.error());
    return tool;
}

Result<> ToolStore::remove(const QString &context, const QString &id) const
{
    Result<QList<Tool>> tools = load(context);
    if (!tools)
        return std::unexpected(tools.error());
    tools->removeIf([&](const Tool &t) { return t.id == id; });
    return save(context, *tools);
}

} // namespace familiar
