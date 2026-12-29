// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `f5d57c7da52c569255d03d1ba265e2e46a15e63ddc151436cd70d89d93e3ddde`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/animation/Skeletons2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::animation2d {

// The base of an implementation of `haylen.animation2d.Skeletons2D`, whose object fills the table of the contract with the functions of the class.
class Skeletons2DProvider {
  public:
    virtual ~Skeletons2DProvider() = default;

    Skeletons2DProvider(const Skeletons2DProvider&) = delete;
    Skeletons2DProvider& operator=(const Skeletons2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Skeletons2DClient getClient() noexcept {
        return Skeletons2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Skeletons2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Skeletons2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Skeletons2DClient getInner() const noexcept {
        return Skeletons2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const Skeletons2DClient::Options& options) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle skeleton) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle skeleton) = 0;

  protected:
    Skeletons2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenAnimation2DSkeletons2DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Skeletons2DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_ANIMATION2D_SKELETONS2D_OPTIONS_TYPE, "haylen.animation2d.Skeletons2D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Skeletons2DProvider*>(self)->getKnownChains(), Skeletons2DClient::kName, "create");
            *result = static_cast<Skeletons2DProvider*>(self)->create(owner, Skeletons2DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle skeleton, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Skeletons2DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Skeletons2DProvider*>(self)->getInstance(skeleton); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Skeletons2DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<Skeletons2DProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle skeleton, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Skeletons2DClient::kName, "release", {}}, [&] { static_cast<Skeletons2DProvider*>(self)->release(skeleton); });
    }

    [[nodiscard]] static const HaylenAnimation2DSkeletons2DTable& getTable() noexcept {
        static constexpr HaylenAnimation2DSkeletons2DTable table{.create = &Skeletons2DProvider::createEntry, .getInstance = &Skeletons2DProvider::getInstanceEntry, .fromInstance = &Skeletons2DProvider::fromInstanceEntry, .release = &Skeletons2DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::animation2d
