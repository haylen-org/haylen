// The command "haylen engine contract" generates this file from `engine/contract/conversation.json`, and the digest of the rest of the file is `caee11f61f76dc247c78ee58272006990e7011605510abeabb79f2aa7a914d23`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenConversation.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::conversation {

// The client of the interface `haylen.conversation.Function`, which calls the table of its provider. A function that a plugin or a script adds to the expressions of conversations, which a condition or an assignment calls by its name with its arguments in parentheses, such as `quests.done("find-key")` or `has("lamp", 2)`.
class FunctionClient final {
  public:
    static constexpr std::string_view kName = "haylen.conversation.Function";

    FunctionClient() = default;
    explicit FunctionClient(HaylenObject object) noexcept : table(static_cast<const HaylenConversationFunctionTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->call == nullptr) {
            return "the function \"call\"";
        }
        return {};
    }

    [[nodiscard]] haylen::core::Variant call(const haylen::core::Variant& arguments) const {
        HaylenVariant result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->call(self, haylen::core::ContractValues::toC(arguments), &result, failure.getError());
        failure.check(code, kName, "call");
        return haylen::core::ContractValues::fromC(result);
    }

  private:
    const HaylenConversationFunctionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::conversation
