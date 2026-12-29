// The command "haylen engine contract" generates this file from `engine/contract/lighting3d.json`, and the digest of the rest of the file is `5b2c7d70ca1309fe65cccdb9cc210f39b94ec04226cbc3692845c02cb5557a10`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/lighting/LightProbes3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::lighting3d {

// The base of an implementation of `haylen.lighting3d.LightProbes3D`, whose object fills the table of the contract with the functions of the class.
class LightProbes3DProvider {
  public:
    virtual ~LightProbes3DProvider() = default;

    LightProbes3DProvider(const LightProbes3DProvider&) = delete;
    LightProbes3DProvider& operator=(const LightProbes3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] LightProbes3DClient getClient() noexcept {
        return LightProbes3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static LightProbes3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<LightProbes3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] LightProbes3DClient getInner() const noexcept {
        return LightProbes3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const LightProbes3DClient::Options& options) = 0;
    virtual void setOfComponent(HaylenHandle probes, std::uint64_t tree, std::uint64_t node) = 0;
    [[nodiscard]] virtual HaylenHandle getOfComponent(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle probes) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle probes) = 0;

  protected:
    LightProbes3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenLighting3DLightProbes3DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LightProbes3DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_LIGHTING3D_LIGHT_PROBES3D_OPTIONS_TYPE, "haylen.lighting3d.LightProbes3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<LightProbes3DProvider*>(self)->getKnownChains(), LightProbes3DClient::kName, "create");
            *result = static_cast<LightProbes3DProvider*>(self)->create(owner, LightProbes3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult setOfComponentEntry(void* self, HaylenHandle probes, uint64_t tree, uint64_t node, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LightProbes3DClient::kName, "setOfComponent", {}}, [&] { static_cast<LightProbes3DProvider*>(self)->setOfComponent(probes, tree, node); });
    }

    static HaylenResult getOfComponentEntry(void* self, uint64_t tree, uint64_t node, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LightProbes3DClient::kName, "getOfComponent", {}}, [&] { *result = static_cast<LightProbes3DProvider*>(self)->getOfComponent(tree, node, owner); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle probes, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LightProbes3DClient::kName, "getInstance", {}}, [&] { *result = static_cast<LightProbes3DProvider*>(self)->getInstance(probes); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LightProbes3DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<LightProbes3DProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle probes, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LightProbes3DClient::kName, "release", {}}, [&] { static_cast<LightProbes3DProvider*>(self)->release(probes); });
    }

    [[nodiscard]] static const HaylenLighting3DLightProbes3DTable& getTable() noexcept {
        static constexpr HaylenLighting3DLightProbes3DTable table{.create = &LightProbes3DProvider::createEntry, .setOfComponent = &LightProbes3DProvider::setOfComponentEntry, .getOfComponent = &LightProbes3DProvider::getOfComponentEntry, .getInstance = &LightProbes3DProvider::getInstanceEntry, .fromInstance = &LightProbes3DProvider::fromInstanceEntry, .release = &LightProbes3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::lighting3d
