// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `0660803b8b24d6496e900235f9c18c1e38c135d8453133a5dd1d35b2d7a6a4d2`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/animation/Clips3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::animation3d {

// The base of an implementation of `haylen.animation3d.Clips3D`, whose object fills the table of the contract with the functions of the class.
class Clips3DProvider {
  public:
    virtual ~Clips3DProvider() = default;

    Clips3DProvider(const Clips3DProvider&) = delete;
    Clips3DProvider& operator=(const Clips3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Clips3DClient getClient() noexcept {
        return Clips3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Clips3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Clips3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Clips3DClient getInner() const noexcept {
        return Clips3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const Clips3DClient::Options& options) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle clip) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle clip) = 0;

  protected:
    Clips3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenAnimation3DClips3DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Clips3DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_ANIMATION3D_CLIPS3D_OPTIONS_TYPE, "haylen.animation3d.Clips3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Clips3DProvider*>(self)->getKnownChains(), Clips3DClient::kName, "create");
            *result = static_cast<Clips3DProvider*>(self)->create(owner, Clips3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle clip, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Clips3DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Clips3DProvider*>(self)->getInstance(clip); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Clips3DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<Clips3DProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle clip, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Clips3DClient::kName, "release", {}}, [&] { static_cast<Clips3DProvider*>(self)->release(clip); });
    }

    [[nodiscard]] static const HaylenAnimation3DClips3DTable& getTable() noexcept {
        static constexpr HaylenAnimation3DClips3DTable table{.create = &Clips3DProvider::createEntry, .getInstance = &Clips3DProvider::getInstanceEntry, .fromInstance = &Clips3DProvider::fromInstanceEntry, .release = &Clips3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::animation3d
