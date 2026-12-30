// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `2872a5db277ce2938483c9260c2b0f34b1681758ee40f803636ce9303c4992f0`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/scenes/TransitionClient.hpp"

namespace haylen::scenes {

// The base of an implementation of `haylen.scenes.Transition`, whose object fills the table of the contract with the functions of the class.
class TransitionProvider {
  public:
    virtual ~TransitionProvider() = default;

    TransitionProvider(const TransitionProvider&) = delete;
    TransitionProvider& operator=(const TransitionProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TransitionClient getClient() noexcept {
        return TransitionClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TransitionProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TransitionProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual TransitionClient::Needs getNeeds() = 0;
    [[nodiscard]] virtual float ease(float progress) = 0;
    virtual void render(const TransitionClient::Frames& frames) = 0;
    virtual void release() noexcept = 0;
    [[nodiscard]] virtual TransitionClient::Placement getPlacement(TransitionClient::Image /*image*/, float /*progress*/) {
        return {};
    }

  protected:
    TransitionProvider() = default;

  private:
    static HaylenResult getNeedsEntry(void* self, HaylenScenesTransitionNeeds* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TransitionClient::kName, "getNeeds", {}}, [&] { *result = TransitionClient::Needs::toC(static_cast<TransitionProvider*>(self)->getNeeds()); });
    }

    static HaylenResult easeEntry(void* self, float progress, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TransitionClient::kName, "ease", {}}, [&] { *result = static_cast<TransitionProvider*>(self)->ease(progress); });
    }

    static HaylenResult renderEntry(void* self, const HaylenScenesTransitionFrames* frames, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TransitionClient::kName, "render", {{frames == nullptr ? nullptr : &frames->header, HAYLEN_SCENES_TRANSITION_FRAMES_TYPE, "haylen.scenes.Transition.Frames"}}}, [&] {
            haylen::core::ContractChain::requireKnown(frames->header.next, static_cast<TransitionProvider*>(self)->getKnownChains(), TransitionClient::kName, "render");
            static_cast<TransitionProvider*>(self)->render(TransitionClient::Frames::fromC(*frames));
        });
        // clang-format on
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TransitionClient::kName, "release", {}}, [&]() noexcept { static_cast<TransitionProvider*>(self)->release(); });
    }

    static HaylenResult getPlacementEntry(void* self, uint32_t image, float progress, HaylenScenesTransitionPlacement* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TransitionClient::kName, "getPlacement", {}}, [&] { *result = TransitionClient::Placement::toC(static_cast<TransitionProvider*>(self)->getPlacement(static_cast<TransitionClient::Image>(image), progress)); });
    }

    [[nodiscard]] static const HaylenScenesTransitionTable& getTable() noexcept {
        static constexpr HaylenScenesTransitionTable table{.getNeeds = &TransitionProvider::getNeedsEntry, .ease = &TransitionProvider::easeEntry, .render = &TransitionProvider::renderEntry, .release = &TransitionProvider::releaseEntry, .getPlacement = &TransitionProvider::getPlacementEntry};
        return table;
    }
};

} // namespace haylen::scenes
