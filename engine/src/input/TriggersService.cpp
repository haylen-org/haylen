#include "input/TriggersService.hpp"

#include <format>
#include <stdexcept>
#include <string>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/input/Triggers.hpp"

namespace haylen::input {

// The trigger of a plugin answers each update in the form of the contract, and the name of the action reaches it only for the call.
HaylenHandle TriggersService::add(std::string_view name, input::TriggerClient trigger, HaylenOwner owner) {
    // clang-format off
    const auto press = [trigger](const input::Triggers::Frame& frame) {
        const input::TriggerClient::Frame request{.action = frame.action, .bound = frame.bound, .boundSeconds = frame.boundSeconds, .frameSeconds = frame.frameSeconds, .seconds = frame.seconds, .memory = frame.memory};
        const input::TriggerClient::Press answer = trigger.press(request);
        return input::Triggers::Press{.down = answer.down, .memory = answer.memory};
    };
    // clang-format on

    std::uint64_t id = 0;
    try {
        id = triggers.add(std::string(name), press, engine->getKernel().getLifetimes().toLifetime(owner));
    } catch (const std::invalid_argument& exception) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, exception.what());
    }

    std::erase_if(added, [this](const auto& entry) { return !triggers.contains(entry.second); });
    const HaylenHandle handle = next++;
    added.emplace(handle, id);
    return handle;
}

void TriggersService::remove(HaylenHandle trigger) {
    const auto found = added.find(trigger);
    if (found == added.end() || !triggers.contains(found->second)) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The trigger {} was removed or its owner ended.", trigger));
    }

    triggers.remove(found->second);
    added.erase(found);
}

} // namespace haylen::input
