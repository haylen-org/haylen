#include "runtime/CrashHandlers.hpp"

#include "runtime/posix/SignalHandlers.hpp"

namespace haylen::platform {

void CrashHandlers::install() {
    posix::SignalHandlers::install();
}

void CrashHandlers::writeFile(const std::filesystem::path::value_type* file, std::span<const std::string_view> pieces) noexcept {
    posix::SignalHandlers::writeFile(file, pieces);
}

} // namespace haylen::platform
