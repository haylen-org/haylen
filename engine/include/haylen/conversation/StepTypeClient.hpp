// The command "haylen engine contract" generates this file from `engine/contract/conversation.json`, and the digest of the rest of the file is `7806cc2b925408e0c05df22d58809f6d2b57d8b935fba1af185e50a2480f2992`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenConversation.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::conversation {

// The client of the interface `haylen.conversation.StepType`, which calls the table of its provider. A kind of step that a plugin or a script adds to conversations, which a step names by the key of the type with its arguments, such as `{"camera.shot": {"target": "smith"}}`, next to an optional `if`. The walk runs the step in its place, and the type sets variables of the walk by its answer.
class StepTypeClient final {
  public:
    static constexpr std::string_view kName = "haylen.conversation.StepType";

    StepTypeClient() = default;
    explicit StepTypeClient(HaylenObject object) noexcept : table(static_cast<const HaylenConversationStepTypeTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->run == nullptr) {
            return "the function \"run\"";
        }
        return {};
    }

    [[nodiscard]] haylen::core::Variant run(const haylen::core::Variant& arguments, const haylen::core::Variant& variables) const {
        HaylenVariant result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->run(self, haylen::core::ContractValues::toC(arguments), haylen::core::ContractValues::toC(variables), &result, failure.getError());
        failure.check(code, kName, "run");
        return haylen::core::ContractValues::fromC(result);
    }

  private:
    const HaylenConversationStepTypeTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::conversation
