// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `b7fa84737108753a38f128dfaf2ab38fbe362c9e98606fa51f000877d583f0f1`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/audio/EffectClient.hpp"
#include "haylen/audio/EffectsClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::audio {

// The base of an implementation of `haylen.audio.Effects`, whose object fills the table of the contract with the functions of the class.
class EffectsProvider {
  public:
    virtual ~EffectsProvider() = default;

    EffectsProvider(const EffectsProvider&) = delete;
    EffectsProvider& operator=(const EffectsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] EffectsClient getClient() noexcept {
        return EffectsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static EffectsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<EffectsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] EffectsClient getInner() const noexcept {
        return EffectsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const EffectsClient::Options& options) = 0;
    [[nodiscard]] virtual HaylenHandle fromObject(EffectClient effect, HaylenOwner owner) = 0;
    [[nodiscard]] virtual EffectClient share(HaylenHandle effect) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle effect) = 0;
    [[nodiscard]] virtual std::uint64_t readFrequencies(HaylenHandle effect, varn_dataview* levels) = 0;
    [[nodiscard]] virtual std::uint64_t readWaveform(HaylenHandle effect, varn_dataview* samples) = 0;
    virtual void release(HaylenHandle effect) = 0;

  protected:
    EffectsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenAudioEffectsOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EffectsClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_AUDIO_EFFECTS_OPTIONS_TYPE, "haylen.audio.Effects.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<EffectsProvider*>(self)->getKnownChains(), EffectsClient::kName, "create");
            *result = static_cast<EffectsProvider*>(self)->create(owner, EffectsClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult fromObjectEntry(void* self, HaylenObject effect, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EffectsClient::kName, "fromObject", {}}, [&] {
            haylen::core::ContractArguments::require(effect, EffectsClient::kName, "fromObject", "effect");
            *result = static_cast<EffectsProvider*>(self)->fromObject(EffectClient(effect), owner);
        });
        // clang-format on
    }

    static HaylenResult shareEntry(void* self, HaylenHandle effect, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EffectsClient::kName, "share", {}}, [&] { *result = static_cast<EffectsProvider*>(self)->share(effect).getObject(); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle effect, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EffectsClient::kName, "getInstance", {}}, [&] { *result = static_cast<EffectsProvider*>(self)->getInstance(effect); });
    }

    static HaylenResult readFrequenciesEntry(void* self, HaylenHandle effect, varn_dataview* levels, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EffectsClient::kName, "readFrequencies", {}}, [&] { *result = static_cast<EffectsProvider*>(self)->readFrequencies(effect, levels); });
    }

    static HaylenResult readWaveformEntry(void* self, HaylenHandle effect, varn_dataview* samples, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EffectsClient::kName, "readWaveform", {}}, [&] { *result = static_cast<EffectsProvider*>(self)->readWaveform(effect, samples); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle effect, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EffectsClient::kName, "release", {}}, [&] { static_cast<EffectsProvider*>(self)->release(effect); });
    }

    [[nodiscard]] static const HaylenAudioEffectsTable& getTable() noexcept {
        static constexpr HaylenAudioEffectsTable table{.create = &EffectsProvider::createEntry, .fromObject = &EffectsProvider::fromObjectEntry, .share = &EffectsProvider::shareEntry, .getInstance = &EffectsProvider::getInstanceEntry, .readFrequencies = &EffectsProvider::readFrequenciesEntry, .readWaveform = &EffectsProvider::readWaveformEntry, .release = &EffectsProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::audio
