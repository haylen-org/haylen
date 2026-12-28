// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `ae497b7b1dc29b7be959469ab98d54176ecae6e4075f4d31a699124fae946667`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::animation {

// The client of the interface `haylen.animation.BlendNode`, which calls the table of its provider. A blend node that a plugin adds by name, which an animator asks in every update for the weights of the layers that it blends, from the parameter that the app moves, such as a blend of walking and running by the speed of a character.
class BlendNodeClient final {
  public:
    // The layers of one animator in one update, with the view of their weights that the blend node writes, which stays valid for the call alone.
    struct Step {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION_BLEND_NODE_STEP_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation.BlendNode.Step";

        std::uint64_t tree{};
        std::uint64_t node{};
        haylen::math::Vec2 parameter{};
        float deltaSeconds{};
        std::uint32_t count{};
        varn_dataview* weights = nullptr;
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimationBlendNodeStep toC(const Step& value) noexcept {
            HaylenAnimationBlendNodeStep result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.tree = value.tree;
            result.node = value.node;
            result.parameter = haylen::core::ContractValues::toC(value.parameter);
            result.deltaSeconds = value.deltaSeconds;
            result.count = value.count;
            result.weights = value.weights;
            return result;
        }
        [[nodiscard]] static Step fromC(const HaylenAnimationBlendNodeStep& value) noexcept {
            Step result;
            result.tree = value.tree;
            result.node = value.node;
            result.parameter = haylen::core::ContractValues::fromC(value.parameter);
            result.deltaSeconds = value.deltaSeconds;
            result.count = value.count;
            result.weights = value.weights;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.animation.BlendNode";

    BlendNodeClient() = default;
    explicit BlendNodeClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimationBlendNodeTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->evaluate == nullptr) {
            return "the function \"evaluate\"";
        }
        return {};
    }

    void evaluate(const BlendNodeClient::Step& step) const {
        const HaylenAnimationBlendNodeStep stepValue = BlendNodeClient::Step::toC(step);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->evaluate(self, &stepValue, failure.getError());
        failure.check(code, kName, "evaluate");
    }

  private:
    const HaylenAnimationBlendNodeTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation
