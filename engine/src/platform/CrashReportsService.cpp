#include "platform/CrashReportsService.hpp"

#include <filesystem>
#include <stdexcept>
#include <string>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "platform/CrashGuard.hpp"

namespace haylen::platform {

// The handlers write the report of a crash while the process ends, so the service outlives every engine.
void CrashReportsService::install(RuntimePlugin& runtime) {
    static auto& service = *new CrashReportsService();
    CrashGuard::install();
    runtime.provide(service);
}

// The path arrives as UTF-8 text, which the conversion turns into a path of the system, wide text on Windows. A path that the handlers cannot keep is a value that the contract refuses as invalid.
void CrashReportsService::setReport(std::string_view path) {
    try {
        CrashGuard::setReport(std::filesystem::path(std::u8string(path.begin(), path.end())));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

std::uint64_t CrashReportsService::getContextRoom() noexcept {
    return CrashGuard::kContextSize;
}

void CrashReportsService::setContext(std::string_view json) noexcept {
    CrashGuard::setContext(json);
}

} // namespace haylen::platform
