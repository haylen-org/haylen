// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `5d51f232cfa6134b4bacd25c687094eff0409d1272553d495813e81e7f8c706f`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/audio/SoundClient.hpp"
#include "haylen/audio/SoundsClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::audio {

// The base of an implementation of `haylen.audio.Sounds`, whose object fills the table of the contract with the functions of the class.
class SoundsProvider {
  public:
    virtual ~SoundsProvider() = default;

    SoundsProvider(const SoundsProvider&) = delete;
    SoundsProvider& operator=(const SoundsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SoundsClient getClient() noexcept {
        return SoundsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SoundsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SoundsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SoundsClient getInner() const noexcept {
        return SoundsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual SoundClient open(haylen::io::PackageReaderClient file, const SoundsClient::Options& options) = 0;
    [[nodiscard]] virtual SoundClient fromInstance(HaylenInstance instance) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(SoundClient sound) = 0;

  protected:
    SoundsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult openEntry(void* self, HaylenObject file, const HaylenAudioSoundsOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, SoundsClient::kName, "open", {{options == nullptr ? nullptr : &options->header, HAYLEN_AUDIO_SOUNDS_OPTIONS_TYPE, "haylen.audio.Sounds.Options"}}}, [&]() noexcept {
            haylen::core::ContractArguments::release<haylen::io::PackageReaderClient>(file);
            if (options != nullptr && options->header.type == HAYLEN_AUDIO_SOUNDS_OPTIONS_TYPE) {
                static_cast<SoundsProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SoundsProvider*>(self)->getKnownChains(), SoundsClient::kName, "open");
            haylen::core::ContractArguments::requireWhole<haylen::io::PackageReaderClient>(file, SoundsClient::kName, "open", "file");
            const auto optionsValue = SoundsClient::Options::fromC(*options);
            handed.pass();
            *result = static_cast<SoundsProvider*>(self)->open(haylen::io::PackageReaderClient(file), optionsValue).getObject();
        });
        // clang-format on
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SoundsClient::kName, "fromInstance", {}}, [&] { *result = static_cast<SoundsProvider*>(self)->fromInstance(instance).getObject(); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenObject sound, HaylenInstance* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SoundsClient::kName, "getInstance", {}}, [&] {
            haylen::core::ContractArguments::require(sound, SoundsClient::kName, "getInstance", "sound");
            *result = static_cast<SoundsProvider*>(self)->getInstance(SoundClient(sound));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenAudioSoundsTable& getTable() noexcept {
        static constexpr HaylenAudioSoundsTable table{.open = &SoundsProvider::openEntry, .fromInstance = &SoundsProvider::fromInstanceEntry, .getInstance = &SoundsProvider::getInstanceEntry};
        return table;
    }
};

} // namespace haylen::audio
