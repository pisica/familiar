#pragma once

#include <QString>

#include <expected>
#include <utility>

namespace familiar {

// The outcome of an operation that can fail: a value, or an error message that
// is ready to show to the user.
//
//   Result<QString> r = store.createContext(name);
//   if (!r)
//       showError(r.error());
template<typename T = void> using Result = std::expected<T, QString>;

[[nodiscard]] inline std::unexpected<QString> failure(QString message)
{
    return std::unexpected<QString>(std::move(message));
}

} // namespace familiar
