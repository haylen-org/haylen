// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `fcd62c77130e2bfde75f0bb485dd345c08970813234af270211a112b1a47df1b`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/input/TriggerClient.hpp"

namespace haylen::input {

// The client of the service `haylen.input.Triggers`, which calls the table of its provider. The triggers that plugins add, which turn the bindings of a button action into its presses next to the triggers of the engine, such as a charge that presses once the bindings stayed down and then let go. An action of an action map names an added trigger by its name in the `type` of its `trigger`, such as `{"type": "fighting.charge", "seconds": 0.8}`, and the map asks the trigger in each update while the action reads.
class TriggersClient final {
  public:
    static constexpr std::string_view kName = "haylen.input.Triggers";

    TriggersClient() = default;
    explicit TriggersClient(HaylenObject object) noexcept : table(static_cast<const HaylenInputTriggersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, TriggerClient trigger, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), trigger.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle trigger) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, trigger, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenInputTriggersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input
