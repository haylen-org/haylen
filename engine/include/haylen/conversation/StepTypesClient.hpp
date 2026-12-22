// The command "haylen engine contract" generates this file from `engine/contract/conversation.json`, and the digest of the rest of the file is `97e0bf65a190256027e47a941384a570d30cde0ce33d2d360224e66f8043b48c`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenConversation.h"
#include "haylen/conversation/StepTypeClient.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::conversation {

// The client of the service `haylen.conversation.StepTypes`, which calls the table of its provider. The kinds of steps that plugins and scripts add to conversations, which a step names by their keys while their owners last.
class StepTypesClient final {
  public:
    static constexpr std::string_view kName = "haylen.conversation.StepTypes";

    StepTypesClient() = default;
    explicit StepTypesClient(HaylenObject object) noexcept : table(static_cast<const HaylenConversationStepTypesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view key, StepTypeClient type, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(key), type.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle type) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, type, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenConversationStepTypesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::conversation
