#pragma once

#include "core/Result.h"
#include "core/Tool.h"

#include <QCoreApplication>
#include <QList>

namespace familiar {

class NoteStore;

// The tools of each game context, stored in <context>/tools.json.
class ToolStore {
    Q_DECLARE_TR_FUNCTIONS(familiar::ToolStore)

public:
    explicit ToolStore(const NoteStore &notes);

    [[nodiscard]] QString toolsFile(const QString &context) const;

    // An unreadable or corrupt file is an error (never silently "no tools"),
    // so a later save can't overwrite the user's tools with an empty list.
    [[nodiscard]] Result<QList<Tool>> load(const QString &context) const;
    [[nodiscard]] Result<> save(const QString &context, const QList<Tool> &tools) const;

    // Adds the tool, or replaces the one with the same id. A tool without an id
    // gets a new one. Returns the tool as stored.
    [[nodiscard]] Result<Tool> upsert(const QString &context, Tool tool) const;
    [[nodiscard]] Result<> remove(const QString &context, const QString &id) const;

private:
    const NoteStore &m_notes;
};

} // namespace familiar
