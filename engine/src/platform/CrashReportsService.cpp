#include "platform/CrashReportsService.hpp"

#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "platform/CrashGuard.hpp"

namespace haylen::platform {

// The handlers write the report of a crash while the process ends, so the plugin of the runtime keeps the service for the whole process.
void CrashReportsService::install(RuntimePlugin& runtime) {
    CrashGuard::install();
    runtime.provide(port::Provision::of(std::make_shared<CrashReportsService>()));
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
