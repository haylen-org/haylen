// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `f766eca572e27f1097937475a8ef7e4c0aba6c47a48929b2156d39ba61c24878`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/physics/SoundOcclusions3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics3d {

// The base of an implementation of `haylen.physics3d.SoundOcclusions3D`, whose object fills the table of the contract with the functions of the class.
class SoundOcclusions3DProvider {
  public:
    virtual ~SoundOcclusions3DProvider() = default;

    SoundOcclusions3DProvider(const SoundOcclusions3DProvider&) = delete;
    SoundOcclusions3DProvider& operator=(const SoundOcclusions3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SoundOcclusions3DClient getClient() noexcept {
        return SoundOcclusions3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SoundOcclusions3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SoundOcclusions3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SoundOcclusions3DClient getInner() const noexcept {
        return SoundOcclusions3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual SoundOcclusions3DClient::Options getDefaultOptions() noexcept = 0;
    virtual HaylenHandle add(HaylenHandle world, HaylenOwner owner, const SoundOcclusions3DClient::Options& options) = 0;
    virtual void configure(HaylenHandle occlusion, const SoundOcclusions3DClient::Options& options) = 0;
    virtual void addVoice(HaylenHandle occlusion, HaylenHandle voice) = 0;
    virtual void removeVoice(HaylenHandle occlusion, HaylenHandle voice) = 0;
    [[nodiscard]] virtual float getBlocked(HaylenHandle occlusion, HaylenHandle voice) = 0;
    virtual void remove(HaylenHandle occlusion) = 0;

  protected:
    SoundOcclusions3DProvider() = default;

  private:
    HaylenObject inner{};

    static void getDefaultOptionsEntry(void* self, HaylenPhysics3DSoundOcclusions3DOptions* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SoundOcclusions3DClient::kName, "getDefaultOptions", {}}, [&]() noexcept { *result = SoundOcclusions3DClient::Options::toC(static_cast<SoundOcclusions3DProvider*>(self)->getDefaultOptions()); });
    }

    static HaylenResult addEntry(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics3DSoundOcclusions3DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SoundOcclusions3DClient::kName, "add", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_SOUND_OCCLUSIONS3D_OPTIONS_TYPE, "haylen.physics3d.SoundOcclusions3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SoundOcclusions3DProvider*>(self)->getKnownChains(), SoundOcclusions3DClient::kName, "add");
            *result = static_cast<SoundOcclusions3DProvider*>(self)->add(world, owner, SoundOcclusions3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult configureEntry(void* self, HaylenHandle occlusion, const HaylenPhysics3DSoundOcclusions3DOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SoundOcclusions3DClient::kName, "configure", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_SOUND_OCCLUSIONS3D_OPTIONS_TYPE, "haylen.physics3d.SoundOcclusions3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SoundOcclusions3DProvider*>(self)->getKnownChains(), SoundOcclusions3DClient::kName, "configure");
            static_cast<SoundOcclusions3DProvider*>(self)->configure(occlusion, SoundOcclusions3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult addVoiceEntry(void* self, HaylenHandle occlusion, HaylenHandle voice, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SoundOcclusions3DClient::kName, "addVoice", {}}, [&] { static_cast<SoundOcclusions3DProvider*>(self)->addVoice(occlusion, voice); });
    }

    static HaylenResult removeVoiceEntry(void* self, HaylenHandle occlusion, HaylenHandle voice, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SoundOcclusions3DClient::kName, "removeVoice", {}}, [&] { static_cast<SoundOcclusions3DProvider*>(self)->removeVoice(occlusion, voice); });
    }

    static HaylenResult getBlockedEntry(void* self, HaylenHandle occlusion, HaylenHandle voice, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SoundOcclusions3DClient::kName, "getBlocked", {}}, [&] { *result = static_cast<SoundOcclusions3DProvider*>(self)->getBlocked(occlusion, voice); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle occlusion, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SoundOcclusions3DClient::kName, "remove", {}}, [&] { static_cast<SoundOcclusions3DProvider*>(self)->remove(occlusion); });
    }

    [[nodiscard]] static const HaylenPhysics3DSoundOcclusions3DTable& getTable() noexcept {
        static constexpr HaylenPhysics3DSoundOcclusions3DTable table{.getDefaultOptions = &SoundOcclusions3DProvider::getDefaultOptionsEntry, .add = &SoundOcclusions3DProvider::addEntry, .configure = &SoundOcclusions3DProvider::configureEntry, .addVoice = &SoundOcclusions3DProvider::addVoiceEntry, .removeVoice = &SoundOcclusions3DProvider::removeVoiceEntry, .getBlocked = &SoundOcclusions3DProvider::getBlockedEntry, .remove = &SoundOcclusions3DProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::physics3d
