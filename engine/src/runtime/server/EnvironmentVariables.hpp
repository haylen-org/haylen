#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace haylen::platform::server {

// The variables of the environment of the process, which the options of the server read.
class EnvironmentVariables final {
  public:
    EnvironmentVariables() = delete;

    // The value of the variable, or nothing where it is not set.
    [[nodiscard]] static std::optional<std::string> read(std::string_view name);
};

} // namespace haylen::platform::server
