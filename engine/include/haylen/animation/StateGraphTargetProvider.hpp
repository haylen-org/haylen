// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `82d10cf575c3177f6e0ab0d42194063b5630163a37734a25a69812f29a44340d`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/animation/StateGraphTargetClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::animation {

// The base of an implementation of `haylen.animation.StateGraphTarget`, whose object fills the table of the contract with the functions of the class.
class StateGraphTargetProvider {
  public:
    virtual ~StateGraphTargetProvider() = default;

    StateGraphTargetProvider(const StateGraphTargetProvider&) = delete;
    StateGraphTargetProvider& operator=(const StateGraphTargetProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] StateGraphTargetClient getClient() noexcept {
        return StateGraphTargetClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static StateGraphTargetProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<StateGraphTargetProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool hasClip(std::string_view clip) = 0;
    [[nodiscard]] virtual bool canBlend() {
        return false;
    }
    [[nodiscard]] virtual float getDuration(std::string_view clip) = 0;
    [[nodiscard]] virtual StateGraphTargetClient::Playback getPlayback() = 0;
    virtual void play(const StateGraphTargetClient::Play& options) = 0;
    virtual void blend(const StateGraphTargetClient::Blend& /*blend*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The character blends no clips.");
    }

  protected:
    StateGraphTargetProvider() = default;

  private:
    static HaylenResult hasClipEntry(void* self, HaylenString clip, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphTargetClient::kName, "hasClip", {}}, [&] { *result = static_cast<StateGraphTargetProvider*>(self)->hasClip(haylen::core::ContractValues::fromC(clip)); });
    }

    static HaylenResult canBlendEntry(void* self, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphTargetClient::kName, "canBlend", {}}, [&] { *result = static_cast<StateGraphTargetProvider*>(self)->canBlend(); });
    }

    static HaylenResult getDurationEntry(void* self, HaylenString clip, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphTargetClient::kName, "getDuration", {}}, [&] { *result = static_cast<StateGraphTargetProvider*>(self)->getDuration(haylen::core::ContractValues::fromC(clip)); });
    }

    static HaylenResult getPlaybackEntry(void* self, HaylenAnimationStateGraphTargetPlayback* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphTargetClient::kName, "getPlayback", {}}, [&] { *result = StateGraphTargetClient::Playback::toC(static_cast<StateGraphTargetProvider*>(self)->getPlayback()); });
    }

    static HaylenResult playEntry(void* self, const HaylenAnimationStateGraphTargetPlay* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphTargetClient::kName, "play", {{options == nullptr ? nullptr : &options->header, HAYLEN_ANIMATION_STATE_GRAPH_TARGET_PLAY_TYPE, "haylen.animation.StateGraphTarget.Play"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<StateGraphTargetProvider*>(self)->getKnownChains(), StateGraphTargetClient::kName, "play");
            static_cast<StateGraphTargetProvider*>(self)->play(StateGraphTargetClient::Play::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult blendEntry(void* self, const HaylenAnimationStateGraphTargetBlend* blend, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphTargetClient::kName, "blend", {{blend == nullptr ? nullptr : &blend->header, HAYLEN_ANIMATION_STATE_GRAPH_TARGET_BLEND_TYPE, "haylen.animation.StateGraphTarget.Blend"}}}, [&] {
            haylen::core::ContractChain::requireKnown(blend->header.next, static_cast<StateGraphTargetProvider*>(self)->getKnownChains(), StateGraphTargetClient::kName, "blend");
            static_cast<StateGraphTargetProvider*>(self)->blend(StateGraphTargetClient::Blend::fromC(*blend));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenAnimationStateGraphTargetTable& getTable() noexcept {
        static constexpr HaylenAnimationStateGraphTargetTable table{.hasClip = &StateGraphTargetProvider::hasClipEntry, .canBlend = &StateGraphTargetProvider::canBlendEntry, .getDuration = &StateGraphTargetProvider::getDurationEntry, .getPlayback = &StateGraphTargetProvider::getPlaybackEntry, .play = &StateGraphTargetProvider::playEntry, .blend = &StateGraphTargetProvider::blendEntry};
        return table;
    }
};

} // namespace haylen::animation
