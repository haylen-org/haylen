// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `ba4a86808084f2363392b784098d09d407fa3c1bf7347244f71b35e3a04af81c`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/animation/BlendNodeClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::animation {

// The base of an implementation of `haylen.animation.BlendNode`, whose object fills the table of the contract with the functions of the class.
class BlendNodeProvider {
  public:
    virtual ~BlendNodeProvider() = default;

    BlendNodeProvider(const BlendNodeProvider&) = delete;
    BlendNodeProvider& operator=(const BlendNodeProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] BlendNodeClient getClient() noexcept {
        return BlendNodeClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static BlendNodeProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<BlendNodeProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void evaluate(const BlendNodeClient::Step& step) = 0;

  protected:
    BlendNodeProvider() = default;

  private:
    static HaylenResult evaluateEntry(void* self, const HaylenAnimationBlendNodeStep* step, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BlendNodeClient::kName, "evaluate", {{step == nullptr ? nullptr : &step->header, HAYLEN_ANIMATION_BLEND_NODE_STEP_TYPE, "haylen.animation.BlendNode.Step"}}}, [&] {
            haylen::core::ContractChain::requireKnown(step->header.next, static_cast<BlendNodeProvider*>(self)->getKnownChains(), BlendNodeClient::kName, "evaluate");
            static_cast<BlendNodeProvider*>(self)->evaluate(BlendNodeClient::Step::fromC(*step));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenAnimationBlendNodeTable& getTable() noexcept {
        static constexpr HaylenAnimationBlendNodeTable table{.evaluate = &BlendNodeProvider::evaluateEntry};
        return table;
    }
};

} // namespace haylen::animation
