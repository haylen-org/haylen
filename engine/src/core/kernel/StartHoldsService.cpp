#include "core/kernel/StartHoldsService.hpp"

#include <stdexcept>
#include <string>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::core {

void StartHoldsService::hold(const StartHoldsClient::Options& options) {
    if (options.owner == 0) {
        throw ContractError(HAYLEN_RESULT_INVALID, "A hold of the start of the app needs an owner, whose end lets the app start. Make one with \"Lifetimes.create\".");
    }

    try {
        holds.hold({.owner = lifetimes.toLifetime(options.owner), .seconds = options.seconds, .reason = std::string(options.reason)});
    } catch (const std::invalid_argument& failure) {
        throw ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

} // namespace haylen::core
