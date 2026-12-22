#include "platform/DebugChannelService.hpp"

#include <thread>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/platform/DevelopmentSession.hpp"

namespace haylen::platform {

void DebugChannelService::send(std::string_view message) {
    const core::Json value = core::Json::parse(message, nullptr, false);
    if (!value.is_object()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A message of the debugger is the JSON text of an object of the Debug Adapter Protocol.");
    }

    if (session != nullptr) {
        session->sendDebug(value);
    }
}

bool DebugChannelService::canHalt() noexcept {
    return session != nullptr && session->canHaltFrames();
}

// The events of the platform come first, so a window that closes ends the halt before the messages of the client run, and the wait keeps a runtime that calls in a loop from spinning.
bool DebugChannelService::pumpHalted() {
    if (!canHalt() || session->pumpHaltedEvents()) {
        return true;
    }

    session->pump();
    std::this_thread::sleep_for(kHaltPoll);
    return false;
}

} // namespace haylen::platform
