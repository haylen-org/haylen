// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `d1f8ea4559c3b4814cca6f20a3fb2cf28f8817e260861c8d999b01d076e342a6`.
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

// The client of the interface `haylen.ai.BehaviorNode`, which calls the table of its provider. A kind of node of behavior trees that a plugin adds by name, such as an attack or a patrol, which the trees of every language name in their descriptions with options of their own. Each node of the kind in a tree keeps a block of memory that the tree holds, so the plugin keeps the progress of every node without objects of its own.
class BehaviorNodeClient final {
  public:
    // One tick of one node of the kind, which stays valid for the call alone.
    struct Step {
        static constexpr std::uint64_t kType = HAYLEN_AI_BEHAVIOR_NODE_STEP_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ai.BehaviorNode.Step";

        std::uint64_t node{};
        haylen::core::Variant options{};
        varn_dataview* memory = nullptr;
        std::uint32_t childCount{};
        float deltaSeconds{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAiBehaviorNodeStep toC(const Step& value) {
            HaylenAiBehaviorNodeStep result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.node = value.node;
            result.options = haylen::core::ContractValues::toC(value.options);
            result.memory = value.memory;
            result.childCount = value.childCount;
            result.deltaSeconds = value.deltaSeconds;
            return result;
        }
        [[nodiscard]] static Step fromC(const HaylenAiBehaviorNodeStep& value) {
            Step result;
            result.node = value.node;
            result.options = haylen::core::ContractValues::fromC(value.options);
            result.memory = value.memory;
            result.childCount = value.childCount;
            result.deltaSeconds = value.deltaSeconds;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ai.BehaviorNode";

    BehaviorNodeClient() = default;
    explicit BehaviorNodeClient(HaylenObject object) noexcept : table(static_cast<const HaylenAiBehaviorNodeTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getMemorySize == nullptr) {
            return "the function \"getMemorySize\"";
        }
        if (table->tick == nullptr) {
            return "the function \"tick\"";
        }
        return {};
    }

    [[nodiscard]] std::uint32_t getMemorySize() const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getMemorySize(self, &result, failure.getError());
        failure.check(code, kName, "getMemorySize");
        return result;
    }

    [[nodiscard]] BehaviorStatus tick(const BehaviorNodeClient::Step& step) const {
        const HaylenAiBehaviorNodeStep stepValue = BehaviorNodeClient::Step::toC(step);
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->tick(self, &stepValue, &result, failure.getError());
        failure.check(code, kName, "tick");
        return static_cast<BehaviorStatus>(result);
    }

  private:
    const HaylenAiBehaviorNodeTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ai
