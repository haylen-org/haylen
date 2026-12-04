#include "platform/ExecutableFolder.hpp"

#include <cstdint>
#include <string>
#include <system_error>

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace haylen::platform {

std::optional<std::filesystem::path> ExecutableFolder::get() {
#if defined(__APPLE__)
    std::uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::string buffer(size, '\0');
    _NSGetExecutablePath(buffer.data(), &size);
    std::error_code error;
    const std::filesystem::path resolved = std::filesystem::canonical(buffer.c_str(), error);
    return (error ? std::filesystem::path(buffer.c_str()) : resolved).parent_path();
#elif defined(__linux__) && !defined(__ANDROID__)
    std::error_code error;
    const std::filesystem::path executable = std::filesystem::read_symlink("/proc/self/exe", error);
    return error ? std::nullopt : std::optional(executable.parent_path());
#else
    return std::nullopt;
#endif
}

} // namespace haylen::platform
