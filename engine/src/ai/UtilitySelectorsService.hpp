#pragma once

#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/ai/UtilitySelector.hpp"
#include "haylen/ai/UtilitySelectorsProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ai {

class AiPlugin;

// The provider of `haylen.ai.UtilitySelectors`, which keeps the utility selectors of plugins by their handles with the inputs of their considerations, which the plugins set before they score. A selector ends once it is released or its owner ends.
class UtilitySelectorsService final : public UtilitySelectorsProvider {
  public:
    explicit UtilitySelectorsService(const AiPlugin& owner) noexcept : plugin(owner) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const UtilitySelectorsClient::Options& options) override;
    void release(HaylenHandle selector) override;
    [[nodiscard]] std::uint32_t addOption(HaylenHandle selector, std::string_view name, float weight) override;
    [[nodiscard]] std::uint32_t addConsideration(HaylenHandle selector, std::uint32_t option, const UtilitySelectorsClient::Consideration& consideration) override;
    void setInput(HaylenHandle selector, std::uint32_t option, std::uint32_t consideration, float value) override;
    [[nodiscard]] float score(HaylenHandle selector, std::uint32_t option) override;
    [[nodiscard]] UtilitySelectorsClient::Choice choose(HaylenHandle selector) override;

  private:
    // A selector with the owner that ends it, how it chooses and the inputs of its considerations, which keep their places as options and considerations join.
    struct Held {
        std::unique_ptr<UtilitySelector> selector;
        core::Lifetime owner;
        float tolerance = 0.0F;
        math::Random random;
        std::deque<std::deque<float>> inputs;
    };

    // Returns the selector of a handle, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released or whose owner ended.
    [[nodiscard]] Held& find(HaylenHandle selector);
    // Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for an index past the options of the selector.
    static void requireOption(const Held& held, HaylenHandle selector, std::uint32_t option);
    // Makes the curve of a consideration from the name of its shape. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for the name `added` and `HAYLEN_RESULT_NOT_FOUND` for a name that neither the engine nor a plugin gives a shape.
    [[nodiscard]] ResponseCurve makeCurve(const UtilitySelectorsClient::Consideration& consideration) const;

    const AiPlugin& plugin;
    core::Engine* engine = nullptr;
    std::map<HaylenHandle, Held> selectors;
    HaylenHandle next = 1;
};

} // namespace haylen::ai
