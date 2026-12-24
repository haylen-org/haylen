// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `d4434e35e2effc3c21d8d5592e38147edf4174179a210d6d11fb2dd58a760d63`.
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

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->enter == nullptr) {
            return "the function \"enter\"";
        }
        if (table->update == nullptr) {
            return "the function \"update\"";
        }
        if (table->exit == nullptr) {
            return "the function \"exit\"";
        }
        return {};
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
