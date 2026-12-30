// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `3052a793f662c47b3e0dfb15d88026c2c494c7b536a978254139ec4120b17407`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/physics/ForceFields3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics3d {

// The base of an implementation of `haylen.physics3d.ForceFields3D`, whose object fills the table of the contract with the functions of the class.
class ForceFields3DProvider {
  public:
    virtual ~ForceFields3DProvider() = default;

    ForceFields3DProvider(const ForceFields3DProvider&) = delete;
    ForceFields3DProvider& operator=(const ForceFields3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ForceFields3DClient getClient() noexcept {
        return ForceFields3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ForceFields3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ForceFields3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ForceFields3DClient getInner() const noexcept {
        return ForceFields3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual ForceFields3DClient::Options getDefaultOptions() noexcept = 0;
    virtual HaylenHandle add(HaylenHandle world, HaylenOwner owner, const ForceFields3DClient::Options& options) = 0;
    virtual void configure(HaylenHandle field, const ForceFields3DClient::Options& options) = 0;
    [[nodiscard]] virtual ForceFields3DClient::State getState(HaylenHandle field) = 0;
    virtual void remove(HaylenHandle field) = 0;

  protected:
    ForceFields3DProvider() = default;

  private:
    HaylenObject inner{};

    static void getDefaultOptionsEntry(void* self, HaylenPhysics3DForceFields3DOptions* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ForceFields3DClient::kName, "getDefaultOptions", {}}, [&]() noexcept { *result = ForceFields3DClient::Options::toC(static_cast<ForceFields3DProvider*>(self)->getDefaultOptions()); });
    }

    static HaylenResult addEntry(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics3DForceFields3DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ForceFields3DClient::kName, "add", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_FORCE_FIELDS3D_OPTIONS_TYPE, "haylen.physics3d.ForceFields3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ForceFields3DProvider*>(self)->getKnownChains(), ForceFields3DClient::kName, "add");
            *result = static_cast<ForceFields3DProvider*>(self)->add(world, owner, ForceFields3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult configureEntry(void* self, HaylenHandle field, const HaylenPhysics3DForceFields3DOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ForceFields3DClient::kName, "configure", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_FORCE_FIELDS3D_OPTIONS_TYPE, "haylen.physics3d.ForceFields3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ForceFields3DProvider*>(self)->getKnownChains(), ForceFields3DClient::kName, "configure");
            static_cast<ForceFields3DProvider*>(self)->configure(field, ForceFields3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult getStateEntry(void* self, HaylenHandle field, HaylenPhysics3DForceFields3DState* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ForceFields3DClient::kName, "getState", {}}, [&] { *result = ForceFields3DClient::State::toC(static_cast<ForceFields3DProvider*>(self)->getState(field)); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle field, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ForceFields3DClient::kName, "remove", {}}, [&] { static_cast<ForceFields3DProvider*>(self)->remove(field); });
    }

    [[nodiscard]] static const HaylenPhysics3DForceFields3DTable& getTable() noexcept {
        static constexpr HaylenPhysics3DForceFields3DTable table{.getDefaultOptions = &ForceFields3DProvider::getDefaultOptionsEntry, .add = &ForceFields3DProvider::addEntry, .configure = &ForceFields3DProvider::configureEntry, .getState = &ForceFields3DProvider::getStateEntry, .remove = &ForceFields3DProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::physics3d
