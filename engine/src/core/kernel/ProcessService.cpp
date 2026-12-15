#include "core/kernel/ProcessService.hpp"

#include <stdexcept>
#include <string>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/EngineHolds.hpp"
#include "haylen/core/Kernel.hpp"

namespace haylen::core {

void ProcessService::exit(std::int32_t status, std::string_view reason) {
    kernel.exit(status, reason);
}

void ProcessService::holdEngine(std::string_view reason, HaylenOwner owner) {
    if (owner == 0) {
        throw ContractError(HAYLEN_RESULT_INVALID, "A hold of the engine needs an owner, whose end lets the engine stop. Make one with \"Lifetimes.create\".");
    }

    try {
        kernel.getEngineHolds().hold(std::string(reason), lifetimes.toLifetime(owner));
    } catch (const std::invalid_argument& failure) {
        throw ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

} // namespace haylen::core
