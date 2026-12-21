#include "runtime/server/EnvironmentVariables.hpp"

#include <cstdlib>
#include <memory>

namespace haylen::platform::server {

// The C library of MSVC hands over a copy of the value that the caller frees, since its `std::getenv` shares one buffer between threads.
std::optional<std::string> EnvironmentVariables::read(std::string_view name) {
    char* value = nullptr;
    std::size_t length = 0;
    if (_dupenv_s(&value, &length, std::string(name).c_str()) != 0 || value == nullptr) {
        return std::nullopt;
    }

    const std::unique_ptr<char, decltype(&std::free)> owned(value, &std::free);
    return std::string(owned.get());
}

} // namespace haylen::platform::server
