#pragma once

#include "core/Result.h"
#include "core/Tool.h"

namespace familiar {

class ToolRunner;

// Launches any tool: programs through the ToolRunner, links in the browser.
[[nodiscard]] Result<> launchTool(ToolRunner &runner, const QString &context, const Tool &tool);

} // namespace familiar
