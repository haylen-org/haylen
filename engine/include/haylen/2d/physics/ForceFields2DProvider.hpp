// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `f386641e4c63aff692b06947ef99a9d77e937b0f092d7538b895089fc5f03655`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/physics/ForceFields2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics2d {

// The base of an implementation of `haylen.physics2d.ForceFields2D`, whose object fills the table of the contract with the functions of the class.
class ForceFields2DProvider {
  public:
    virtual ~ForceFields2DProvider() = default;

    ForceFields2DProvider(const ForceFields2DProvider&) = delete;
    ForceFields2DProvider& operator=(const ForceFields2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ForceFields2DClient getClient() noexcept {
        return ForceFields2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ForceFields2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ForceFields2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ForceFields2DClient getInner() const noexcept {
        return ForceFields2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual ForceFields2DClient::Options getDefaultOptions() noexcept = 0;
    virtual HaylenHandle add(HaylenHandle world, HaylenOwner owner, const ForceFields2DClient::Options& options) = 0;
    virtual void configure(HaylenHandle field, const ForceFields2DClient::Options& options) = 0;
    [[nodiscard]] virtual ForceFields2DClient::State getState(HaylenHandle field) = 0;
    virtual void remove(HaylenHandle field) = 0;

  protected:
    ForceFields2DProvider() = default;

  private:
    HaylenObject inner{};

    static void getDefaultOptionsEntry(void* self, HaylenPhysics2DForceFields2DOptions* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ForceFields2DClient::kName, "getDefaultOptions", {}}, [&]() noexcept { *result = ForceFields2DClient::Options::toC(static_cast<ForceFields2DProvider*>(self)->getDefaultOptions()); });
    }

    static HaylenResult addEntry(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics2DForceFields2DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ForceFields2DClient::kName, "add", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_FORCE_FIELDS2D_OPTIONS_TYPE, "haylen.physics2d.ForceFields2D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ForceFields2DProvider*>(self)->getKnownChains(), ForceFields2DClient::kName, "add");
            *result = static_cast<ForceFields2DProvider*>(self)->add(world, owner, ForceFields2DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult configureEntry(void* self, HaylenHandle field, const HaylenPhysics2DForceFields2DOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ForceFields2DClient::kName, "configure", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_FORCE_FIELDS2D_OPTIONS_TYPE, "haylen.physics2d.ForceFields2D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ForceFields2DProvider*>(self)->getKnownChains(), ForceFields2DClient::kName, "configure");
            static_cast<ForceFields2DProvider*>(self)->configure(field, ForceFields2DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult getStateEntry(void* self, HaylenHandle field, HaylenPhysics2DForceFields2DState* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ForceFields2DClient::kName, "getState", {}}, [&] { *result = ForceFields2DClient::State::toC(static_cast<ForceFields2DProvider*>(self)->getState(field)); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle field, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ForceFields2DClient::kName, "remove", {}}, [&] { static_cast<ForceFields2DProvider*>(self)->remove(field); });
    }

    [[nodiscard]] static const HaylenPhysics2DForceFields2DTable& getTable() noexcept {
        static constexpr HaylenPhysics2DForceFields2DTable table{.getDefaultOptions = &ForceFields2DProvider::getDefaultOptionsEntry, .add = &ForceFields2DProvider::addEntry, .configure = &ForceFields2DProvider::configureEntry, .getState = &ForceFields2DProvider::getStateEntry, .remove = &ForceFields2DProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::physics2d
