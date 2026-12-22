#include "ai/StateMachinesService.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"

namespace haylen::ai {

// The machines whose owners ended leave with every new one, so the handles never pile up.
HaylenHandle StateMachinesService::create(HaylenOwner owner, const StateMachinesClient::Options& options) {
    std::erase_if(machines, [](const auto& entry) { return entry.second.owner.isEnded(); });
    const HaylenHandle handle = next++;
    machines.emplace(handle, Held{.machine = std::make_unique<StateMachine>(), .owner = engine->getKernel().getLifetimes().toLifetime(owner), .initial = std::string(options.initial)});
    return handle;
}

void StateMachinesService::release(HaylenHandle machine) {
    static_cast<void>(find(machine));
    machines.erase(machine);
}

void StateMachinesService::addState(HaylenHandle machine, std::string_view name, MachineStateClient state) {
    StateMachine& found = *find(machine).machine;
    const StateMachine::Callbacks callbacks{
        .enter = [state] { state.enter(); },
        .update = [state](float deltaSeconds) { state.update(deltaSeconds); },
        .exit = [state] { state.exit(); },
    };

    try {
        found.add(std::string(name), callbacks);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void StateMachinesService::change(HaylenHandle machine, std::string_view name) {
    StateMachine& found = *find(machine).machine;
    if (!found.has(name)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The state machine {} has no state named \"{}\".", machine, name));
    }

    found.change(name);
}

// A machine whose first update comes before any change enters its initial state first.
void StateMachinesService::update(HaylenHandle machine, float deltaSeconds) {
    Held& found = find(machine);
    if (found.machine->getCurrent().empty() && !found.initial.empty()) {
        if (!found.machine->has(found.initial)) {
            throw std::logic_error(std::format("The state machine {} starts in the state \"{}\", which it lacks. Add the state before the first update of the machine.", machine, found.initial));
        }

        found.machine->change(found.initial);
    }

    found.machine->update(deltaSeconds);
}

std::string_view StateMachinesService::getCurrent(HaylenHandle machine) {
    return find(machine).machine->getCurrent();
}

std::string_view StateMachinesService::getPrevious(HaylenHandle machine) {
    return find(machine).machine->getPrevious();
}

float StateMachinesService::getElapsed(HaylenHandle machine) {
    return find(machine).machine->getElapsed();
}

StateMachinesService::Held& StateMachinesService::find(HaylenHandle machine) {
    const auto found = machines.find(machine);
    if (found == machines.end() || found->second.owner.isEnded()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The state machine {} was released or its owner ended.", machine));
    }

    return found->second;
}

} // namespace haylen::ai
