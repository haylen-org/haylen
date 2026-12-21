#include "runtime/server/EnvironmentVariables.hpp"

#include <cstdlib>

namespace haylen::platform::server {

std::optional<std::string> EnvironmentVariables::read(std::string_view name) {
    const char* value = std::getenv(std::string(name).c_str());
    if (value == nullptr) {
        return std::nullopt;
    }

    return std::string(value);
}

} // namespace haylen::platform::server
