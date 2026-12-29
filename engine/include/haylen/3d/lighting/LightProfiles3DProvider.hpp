// The command "haylen engine contract" generates this file from `engine/contract/lighting3d.json`, and the digest of the rest of the file is `1815ed72ab41b5c838cbe6f46464439ee2f42c4bf1a940bd297d51e0f74aa5ec`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/lighting/LightProfiles3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::lighting3d {

// The base of an implementation of `haylen.lighting3d.LightProfiles3D`, whose object fills the table of the contract with the functions of the class.
class LightProfiles3DProvider {
  public:
    virtual ~LightProfiles3DProvider() = default;

    LightProfiles3DProvider(const LightProfiles3DProvider&) = delete;
    LightProfiles3DProvider& operator=(const LightProfiles3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] LightProfiles3DClient getClient() noexcept {
        return LightProfiles3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static LightProfiles3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<LightProfiles3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] LightProfiles3DClient getInner() const noexcept {
        return LightProfiles3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const LightProfiles3DClient::Options& options) = 0;
    [[nodiscard]] virtual HaylenHandle read(HaylenOwner owner, std::string_view text, std::string_view name) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle profile) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle profile) = 0;

  protected:
    LightProfiles3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenLighting3DLightProfiles3DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LightProfiles3DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_LIGHTING3D_LIGHT_PROFILES3D_OPTIONS_TYPE, "haylen.lighting3d.LightProfiles3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<LightProfiles3DProvider*>(self)->getKnownChains(), LightProfiles3DClient::kName, "create");
            *result = static_cast<LightProfiles3DProvider*>(self)->create(owner, LightProfiles3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult readEntry(void* self, HaylenOwner owner, HaylenString text, HaylenString name, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LightProfiles3DClient::kName, "read", {}}, [&] { *result = static_cast<LightProfiles3DProvider*>(self)->read(owner, haylen::core::ContractValues::fromC(text), haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle profile, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LightProfiles3DClient::kName, "getInstance", {}}, [&] { *result = static_cast<LightProfiles3DProvider*>(self)->getInstance(profile); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LightProfiles3DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<LightProfiles3DProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle profile, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LightProfiles3DClient::kName, "release", {}}, [&] { static_cast<LightProfiles3DProvider*>(self)->release(profile); });
    }

    [[nodiscard]] static const HaylenLighting3DLightProfiles3DTable& getTable() noexcept {
        static constexpr HaylenLighting3DLightProfiles3DTable table{.create = &LightProfiles3DProvider::createEntry, .read = &LightProfiles3DProvider::readEntry, .getInstance = &LightProfiles3DProvider::getInstanceEntry, .fromInstance = &LightProfiles3DProvider::fromInstanceEntry, .release = &LightProfiles3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::lighting3d
