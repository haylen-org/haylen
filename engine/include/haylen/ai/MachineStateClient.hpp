// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `edea0955c5bb29ee5e12336cffdf1e46634ccfd3a9be62629aaf21116180744b`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAi.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::ai {

// The client of the interface `haylen.ai.MachineState`, which calls the table of its provider. A state of a state machine of `haylen.ai.StateMachines`, which the machine enters, updates while it is the current state and exits.
class MachineStateClient final {
  public:
    static constexpr std::string_view kName = "haylen.ai.MachineState";

    MachineStateClient() = default;
    explicit MachineStateClient(HaylenObject object) noexcept : table(static_cast<const HaylenAiMachineStateTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void enter() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->enter(self, failure.getError());
        failure.check(code, kName, "enter");
    }

    void update(float deltaSeconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, deltaSeconds, failure.getError());
        failure.check(code, kName, "update");
    }

    void exit() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->exit(self, failure.getError());
        failure.check(code, kName, "exit");
    }

  private:
    const HaylenAiMachineStateTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ai
