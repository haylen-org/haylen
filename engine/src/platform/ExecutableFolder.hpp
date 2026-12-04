#pragma once

#include <filesystem>
#include <optional>

namespace haylen::platform {

// The folder of the executable of the process, from the system of the build: the one of POSIX in `posix/ExecutableFolder.cpp`, the one of Windows in `windows/ExecutableFolder.cpp`, or none in `unavailable/ExecutableFolder.cpp`, where the system tells no path of the executable.
class ExecutableFolder final {
  public:
    ExecutableFolder() = delete;

    // The resolved folder of the executable, or nothing where the system tells none, such as on Android.
    [[nodiscard]] static std::optional<std::filesystem::path> get();
};

} // namespace haylen::platform
