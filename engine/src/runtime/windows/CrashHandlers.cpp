#include "runtime/CrashHandlers.hpp"

#include "runtime/windows/ExceptionHandler.hpp"

namespace haylen::platform {

void CrashHandlers::install() {
    windows::ExceptionHandler::install();
}

void CrashHandlers::writeFile(const std::filesystem::path::value_type* file, std::span<const std::string_view> pieces) noexcept {
    windows::ExceptionHandler::writeFile(file, pieces);
}

} // namespace haylen::platform
