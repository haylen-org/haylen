#include "ai/StateMachinesService.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Owners.hpp"

namespace haylen::ai {

// The machines whose owners ended leave with every new one, so the handles never pile up.
HaylenHandle StateMachinesService::create(HaylenOwner owner, const StateMachinesClient::Options& options) {
    std::erase_if(machines, [](const auto& entry) { return !entry.second->isLive(); });
    const auto held = std::make_shared<Held>();
    held->owner = core::Owners(engine->getKernel()).toLifetime(owner);
    held->initial = options.initial;

    const HaylenHandle handle = next++;
    machines.emplace(handle, held);
    return handle;
}

void StateMachinesService::release(HaylenHandle machine) {
    find(machine)->released = true;
    machines.erase(machine);
}

void StateMachinesService::addState(HaylenHandle machine, std::string_view name, MachineStateClient state) {
    const std::shared_ptr<Held> found = find(machine);
    const Held& held = *found;
    // clang-format off
    const StateMachine::Callbacks callbacks{
        .enter = [&held, state] {
            if (held.isLive()) {
                state.enter();
            }
        },
        .update = [&held, state](float deltaSeconds) {
            if (held.isLive()) {
                state.update(deltaSeconds);
            }
        },
        .exit = [&held, state] {
            if (held.isLive()) {
                state.exit();
            }
        },
    };
    // clang-format on

    try {
        found->machine.add(std::string(name), callbacks);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void StateMachinesService::change(HaylenHandle machine, std::string_view name) {
    const std::shared_ptr<Held> found = find(machine);
    if (!found->machine.has(name)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The state machine {} has no state named \"{}\".", machine, name));
    }

    found->machine.change(name);
}

// A machine whose first update comes before any change enters its initial state first.
void StateMachinesService::update(HaylenHandle machine, float deltaSeconds) {
    const std::shared_ptr<Held> found = find(machine);
    if (found->machine.getCurrent().empty() && !found->initial.empty()) {
        if (!found->machine.has(found->initial)) {
            throw std::logic_error(std::format("The state machine {} starts in the state \"{}\", which it lacks. Add the state before the first update of the machine.", machine, found->initial));
        }

        found->machine.change(found->initial);
    }

    found->machine.update(deltaSeconds);
}

std::string_view StateMachinesService::getCurrent(HaylenHandle machine) {
    return find(machine)->machine.getCurrent();
}

std::string_view StateMachinesService::getPrevious(HaylenHandle machine) {
    return find(machine)->machine.getPrevious();
}

double StateMachinesService::getElapsed(HaylenHandle machine) {
    return find(machine)->machine.getElapsed();
}

std::shared_ptr<StateMachinesService::Held> StateMachinesService::find(HaylenHandle machine) {
    const auto found = machines.find(machine);
    if (found == machines.end() || !found->second->isLive()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The state machine {} was released or its owner ended.", machine));
    }

    return found->second;
}

} // namespace haylen::ai
