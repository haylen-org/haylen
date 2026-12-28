// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `4d245cf79a0006f86cf6e3ea5e15eb4ed59c80f648b6a7658f3161344d0bf374`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/ai/BehaviorStatus.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::ai {

// The client of the service `haylen.ai.BehaviorTrees`, which calls the table of its provider. The behavior trees that plugins make from descriptions and tick by their handles, and the functions that a node of a plugin calls while it ticks to tick its children and to share the values of the blackboard of its tree.
class BehaviorTreesClient final {
  public:
    // The description of a tree and the values that its blackboard starts with.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_AI_BEHAVIOR_TREES_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ai.BehaviorTrees.Options";

        haylen::core::Variant description{};
        haylen::core::Variant blackboard{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAiBehaviorTreesOptions toC(const Options& value) {
            HaylenAiBehaviorTreesOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.description = haylen::core::ContractValues::toC(value.description);
            result.blackboard = haylen::core::ContractValues::toC(value.blackboard);
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenAiBehaviorTreesOptions& value) {
            Options result;
            result.description = haylen::core::ContractValues::fromC(value.description);
            result.blackboard = haylen::core::ContractValues::fromC(value.blackboard);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ai.BehaviorTrees";

    BehaviorTreesClient() = default;
    explicit BehaviorTreesClient(HaylenObject object) noexcept : table(static_cast<const HaylenAiBehaviorTreesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const BehaviorTreesClient::Options& options) const {
        const HaylenAiBehaviorTreesOptions optionsValue = BehaviorTreesClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void release(HaylenHandle tree) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, tree, failure.getError());
        failure.check(code, kName, "release");
    }

    [[nodiscard]] BehaviorStatus tick(HaylenHandle tree, float deltaSeconds) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->tick(self, tree, deltaSeconds, &result, failure.getError());
        failure.check(code, kName, "tick");
        return static_cast<BehaviorStatus>(result);
    }

    void reset(HaylenHandle tree) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->reset(self, tree, failure.getError());
        failure.check(code, kName, "reset");
    }

    [[nodiscard]] haylen::core::Variant getValue(HaylenHandle tree, std::string_view key) const {
        HaylenVariant result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getValue(self, tree, haylen::core::ContractValues::toC(key), &result, failure.getError());
        failure.check(code, kName, "getValue");
        return haylen::core::ContractValues::fromC(result);
    }

    void setValue(HaylenHandle tree, std::string_view key, const haylen::core::Variant& value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setValue(self, tree, haylen::core::ContractValues::toC(key), haylen::core::ContractValues::toC(value), failure.getError());
        failure.check(code, kName, "setValue");
    }

    [[nodiscard]] BehaviorStatus tickChild(std::uint64_t node, std::uint32_t index, float deltaSeconds) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->tickChild(self, node, index, deltaSeconds, &result, failure.getError());
        failure.check(code, kName, "tickChild");
        return static_cast<BehaviorStatus>(result);
    }

    void resetChild(std::uint64_t node, std::uint32_t index) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->resetChild(self, node, index, failure.getError());
        failure.check(code, kName, "resetChild");
    }

    [[nodiscard]] haylen::core::Variant getNodeValue(std::uint64_t node, std::string_view key) const {
        HaylenVariant result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getNodeValue(self, node, haylen::core::ContractValues::toC(key), &result, failure.getError());
        failure.check(code, kName, "getNodeValue");
        return haylen::core::ContractValues::fromC(result);
    }

    void setNodeValue(std::uint64_t node, std::string_view key, const haylen::core::Variant& value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setNodeValue(self, node, haylen::core::ContractValues::toC(key), haylen::core::ContractValues::toC(value), failure.getError());
        failure.check(code, kName, "setNodeValue");
    }

  private:
    const HaylenAiBehaviorTreesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ai
