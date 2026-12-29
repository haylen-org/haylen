// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `94b9301562caff7099296818ee282bfbac89e17b9582efae9b187cd3df38a535`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/animation/Skeletons3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::animation3d {

// The base of an implementation of `haylen.animation3d.Skeletons3D`, whose object fills the table of the contract with the functions of the class.
class Skeletons3DProvider {
  public:
    virtual ~Skeletons3DProvider() = default;

    Skeletons3DProvider(const Skeletons3DProvider&) = delete;
    Skeletons3DProvider& operator=(const Skeletons3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Skeletons3DClient getClient() noexcept {
        return Skeletons3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Skeletons3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Skeletons3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Skeletons3DClient getInner() const noexcept {
        return Skeletons3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const Skeletons3DClient::Options& options) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle skeleton) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle skeleton) = 0;

  protected:
    Skeletons3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenAnimation3DSkeletons3DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Skeletons3DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_ANIMATION3D_SKELETONS3D_OPTIONS_TYPE, "haylen.animation3d.Skeletons3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Skeletons3DProvider*>(self)->getKnownChains(), Skeletons3DClient::kName, "create");
            *result = static_cast<Skeletons3DProvider*>(self)->create(owner, Skeletons3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle skeleton, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Skeletons3DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Skeletons3DProvider*>(self)->getInstance(skeleton); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Skeletons3DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<Skeletons3DProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle skeleton, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Skeletons3DClient::kName, "release", {}}, [&] { static_cast<Skeletons3DProvider*>(self)->release(skeleton); });
    }

    [[nodiscard]] static const HaylenAnimation3DSkeletons3DTable& getTable() noexcept {
        static constexpr HaylenAnimation3DSkeletons3DTable table{.create = &Skeletons3DProvider::createEntry, .getInstance = &Skeletons3DProvider::getInstanceEntry, .fromInstance = &Skeletons3DProvider::fromInstanceEntry, .release = &Skeletons3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::animation3d
