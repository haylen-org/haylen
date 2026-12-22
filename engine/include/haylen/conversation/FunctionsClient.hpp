// The command "haylen engine contract" generates this file from `engine/contract/conversation.json`, and the digest of the rest of the file is `c9890388a36f980e6f9a14cfca36ed01d306066e54ca4041b0cd2c40e0fa57b8`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenConversation.h"
#include "haylen/conversation/FunctionClient.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::conversation {

// The client of the service `haylen.conversation.Functions`, which calls the table of its provider. The functions that plugins and scripts add to the expressions of conversations, which every walk calls by their names while their owners last.
class FunctionsClient final {
  public:
    static constexpr std::string_view kName = "haylen.conversation.Functions";

    FunctionsClient() = default;
    explicit FunctionsClient(HaylenObject object) noexcept : table(static_cast<const HaylenConversationFunctionsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, FunctionClient function, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), function.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle function) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, function, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenConversationFunctionsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::conversation
