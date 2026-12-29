// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `19dd6588310824693c760089b6f93f53b2ae073a023fef9b90bcd447fe074649`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/AudioSessionClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.AudioSession`, whose object fills the table of the contract with the functions of the class.
class AudioSessionProvider {
  public:
    virtual ~AudioSessionProvider() = default;

    AudioSessionProvider(const AudioSessionProvider&) = delete;
    AudioSessionProvider& operator=(const AudioSessionProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] AudioSessionClient getClient() noexcept {
        return AudioSessionClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static AudioSessionProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<AudioSessionProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] AudioSessionClient getInner() const noexcept {
        return AudioSessionClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void apply(const AudioSessionClient::State& state) = 0;
    virtual void endInterruption(HaylenCallback answer) = 0;

  protected:
    AudioSessionProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult applyEntry(void* self, const HaylenPlatformAudioSessionState* state, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AudioSessionClient::kName, "apply", {{state == nullptr ? nullptr : &state->header, HAYLEN_PLATFORM_AUDIO_SESSION_STATE_TYPE, "haylen.platform.AudioSession.State"}}}, [&] {
            haylen::core::ContractChain::requireKnown(state->header.next, static_cast<AudioSessionProvider*>(self)->getKnownChains(), AudioSessionClient::kName, "apply");
            static_cast<AudioSessionProvider*>(self)->apply(AudioSessionClient::State::fromC(*state));
        });
        // clang-format on
    }

    static HaylenResult endInterruptionEntry(void* self, HaylenCallback answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AudioSessionClient::kName, "endInterruption", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<AudioSessionProvider*>(self)->endInterruption(answer);
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPlatformAudioSessionTable& getTable() noexcept {
        static constexpr HaylenPlatformAudioSessionTable table{.apply = &AudioSessionProvider::applyEntry, .endInterruption = &AudioSessionProvider::endInterruptionEntry};
        return table;
    }
};

} // namespace haylen::platform
