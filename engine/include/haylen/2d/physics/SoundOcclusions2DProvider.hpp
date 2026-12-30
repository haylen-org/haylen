// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `610cd3a6f5a28b2bf25b945d1a829c1ec1b1c07a5be3e37e0bd0891c845c6f0c`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/physics/SoundOcclusions2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics2d {

// The base of an implementation of `haylen.physics2d.SoundOcclusions2D`, whose object fills the table of the contract with the functions of the class.
class SoundOcclusions2DProvider {
  public:
    virtual ~SoundOcclusions2DProvider() = default;

    SoundOcclusions2DProvider(const SoundOcclusions2DProvider&) = delete;
    SoundOcclusions2DProvider& operator=(const SoundOcclusions2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SoundOcclusions2DClient getClient() noexcept {
        return SoundOcclusions2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SoundOcclusions2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SoundOcclusions2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SoundOcclusions2DClient getInner() const noexcept {
        return SoundOcclusions2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual SoundOcclusions2DClient::Options getDefaultOptions() noexcept = 0;
    virtual HaylenHandle add(HaylenHandle world, HaylenOwner owner, const SoundOcclusions2DClient::Options& options) = 0;
    virtual void configure(HaylenHandle occlusion, const SoundOcclusions2DClient::Options& options) = 0;
    virtual void addVoice(HaylenHandle occlusion, HaylenHandle voice) = 0;
    virtual void removeVoice(HaylenHandle occlusion, HaylenHandle voice) = 0;
    [[nodiscard]] virtual float getBlocked(HaylenHandle occlusion, HaylenHandle voice) = 0;
    virtual void remove(HaylenHandle occlusion) = 0;

  protected:
    SoundOcclusions2DProvider() = default;

  private:
    HaylenObject inner{};

    static void getDefaultOptionsEntry(void* self, HaylenPhysics2DSoundOcclusions2DOptions* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SoundOcclusions2DClient::kName, "getDefaultOptions", {}}, [&]() noexcept { *result = SoundOcclusions2DClient::Options::toC(static_cast<SoundOcclusions2DProvider*>(self)->getDefaultOptions()); });
    }

    static HaylenResult addEntry(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics2DSoundOcclusions2DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SoundOcclusions2DClient::kName, "add", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_SOUND_OCCLUSIONS2D_OPTIONS_TYPE, "haylen.physics2d.SoundOcclusions2D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SoundOcclusions2DProvider*>(self)->getKnownChains(), SoundOcclusions2DClient::kName, "add");
            *result = static_cast<SoundOcclusions2DProvider*>(self)->add(world, owner, SoundOcclusions2DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult configureEntry(void* self, HaylenHandle occlusion, const HaylenPhysics2DSoundOcclusions2DOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SoundOcclusions2DClient::kName, "configure", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_SOUND_OCCLUSIONS2D_OPTIONS_TYPE, "haylen.physics2d.SoundOcclusions2D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SoundOcclusions2DProvider*>(self)->getKnownChains(), SoundOcclusions2DClient::kName, "configure");
            static_cast<SoundOcclusions2DProvider*>(self)->configure(occlusion, SoundOcclusions2DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult addVoiceEntry(void* self, HaylenHandle occlusion, HaylenHandle voice, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SoundOcclusions2DClient::kName, "addVoice", {}}, [&] { static_cast<SoundOcclusions2DProvider*>(self)->addVoice(occlusion, voice); });
    }

    static HaylenResult removeVoiceEntry(void* self, HaylenHandle occlusion, HaylenHandle voice, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SoundOcclusions2DClient::kName, "removeVoice", {}}, [&] { static_cast<SoundOcclusions2DProvider*>(self)->removeVoice(occlusion, voice); });
    }

    static HaylenResult getBlockedEntry(void* self, HaylenHandle occlusion, HaylenHandle voice, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SoundOcclusions2DClient::kName, "getBlocked", {}}, [&] { *result = static_cast<SoundOcclusions2DProvider*>(self)->getBlocked(occlusion, voice); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle occlusion, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SoundOcclusions2DClient::kName, "remove", {}}, [&] { static_cast<SoundOcclusions2DProvider*>(self)->remove(occlusion); });
    }

    [[nodiscard]] static const HaylenPhysics2DSoundOcclusions2DTable& getTable() noexcept {
        static constexpr HaylenPhysics2DSoundOcclusions2DTable table{.getDefaultOptions = &SoundOcclusions2DProvider::getDefaultOptionsEntry, .add = &SoundOcclusions2DProvider::addEntry, .configure = &SoundOcclusions2DProvider::configureEntry, .addVoice = &SoundOcclusions2DProvider::addVoiceEntry, .removeVoice = &SoundOcclusions2DProvider::removeVoiceEntry, .getBlocked = &SoundOcclusions2DProvider::getBlockedEntry, .remove = &SoundOcclusions2DProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::physics2d
