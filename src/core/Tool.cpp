#include "core/Tool.h"

#include <QDir>

using namespace Qt::StringLiterals;

namespace familiar {
namespace {

// JSON keys of tools.json.
namespace key {
const QString id = u"id"_s;
const QString name = u"name"_s;
const QString kind = u"kind"_s;
const QString command = u"command"_s;
const QString arguments = u"arguments"_s;
const QString workingDirectory = u"workingDirectory"_s;
const QString stopOnQuit = u"stopOnQuit"_s;
const QString url = u"url"_s;
const QString startWithContext = u"startWithContext"_s;
} // namespace key

const QString kProgram = u"program"_s;
const QString kLink = u"link"_s;
} // namespace

QJsonObject Tool::toJson() const
{
    QJsonObject json{
        {key::id, id},
        {key::name, name},
        {key::kind, isLink() ? kLink : kProgram},
        {key::startWithContext, startWithContext},
    };
    if (isLink()) {
        json[key::url] = url;
    } else {
        json[key::command] = command;
        json[key::arguments] = arguments;
        json[key::workingDirectory] = workingDirectory;
        json[key::stopOnQuit] = stopOnQuit;
    }
    return json;
}

Tool Tool::fromJson(const QJsonObject &json)
{
    Tool tool;
    tool.id = json[key::id].toString();
    tool.name = json[key::name].toString();
    tool.kind = json[key::kind].toString() == kLink ? Kind::Link : Kind::Program;
    tool.command = json[key::command].toString();
    tool.arguments = json[key::arguments].toString();
    tool.workingDirectory = json[key::workingDirectory].toString();
    tool.stopOnQuit = json[key::stopOnQuit].toBool();
    tool.url = json[key::url].toString();
    tool.startWithContext = json[key::startWithContext].toBool();
    return tool;
}

QString expandHome(const QString &path)
{
    if (path == u"~"_s)
        return QDir::homePath();
    if (path.startsWith(u"~/"_s))
        return QDir::homePath() + path.mid(1);
    return path;
}

} // namespace familiar
