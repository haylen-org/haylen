// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `8b3c7bfb8aef731cc4855375f55bb10829998fa25077cf4ff3270e09be1a69db`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/ai/BehaviorNodeClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::ai {

// The client of the service `haylen.ai.BehaviorNodes`, which calls the table of its provider. The kinds of nodes of behavior trees that plugins add by name, which the descriptions of trees name as the kind of a node.
class BehaviorNodesClient final {
  public:
    static constexpr std::string_view kName = "haylen.ai.BehaviorNodes";

    BehaviorNodesClient() = default;
    explicit BehaviorNodesClient(HaylenObject object) noexcept : table(static_cast<const HaylenAiBehaviorNodesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, BehaviorNodeClient entry, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), entry.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle entry) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, entry, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] BehaviorNodeClient find(std::string_view name) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->find(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "find");
        failure.require(result, kName, "find");
        return BehaviorNodeClient(result);
    }

  private:
    const HaylenAiBehaviorNodesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ai
