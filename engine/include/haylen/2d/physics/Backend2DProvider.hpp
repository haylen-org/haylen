// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `28611ceae4dc21bcd1b12f1774218a66c007e16c51e98e454f4e37c1930dfe6a`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/physics/Backend2DClient.hpp"
#include "haylen/2d/physics/PhysicsCapabilities2D.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::physics2d {

// The base of an implementation of `haylen.physics2d.Backend2D`, whose object fills the table of the contract with the functions of the class.
class Backend2DProvider {
  public:
    virtual ~Backend2DProvider() = default;

    Backend2DProvider(const Backend2DProvider&) = delete;
    Backend2DProvider& operator=(const Backend2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Backend2DClient getClient() noexcept {
        return Backend2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Backend2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Backend2DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view getName() noexcept = 0;
    [[nodiscard]] virtual PhysicsCapabilities2D getCapabilities() noexcept {
        return {};
    }
    [[nodiscard]] virtual Simulation2DClient createSimulation(const Simulation2DClient::Settings& options) = 0;

  protected:
    Backend2DProvider() = default;

  private:
    static HaylenString getNameEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Backend2DProvider*>(self)->getName()); });
    }

    static void getCapabilitiesEntry(void* self, HaylenPhysics2DPhysicsCapabilities2D* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = PhysicsCapabilities2D::toC(static_cast<Backend2DProvider*>(self)->getCapabilities()); });
    }

    static HaylenResult createSimulationEntry(void* self, const HaylenPhysics2DSimulation2DSettings* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Backend2DClient::kName, "createSimulation", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_SIMULATION2D_SETTINGS_TYPE, "haylen.physics2d.Simulation2D.Settings"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Backend2DProvider*>(self)->getKnownChains(), Backend2DClient::kName, "createSimulation");
            *result = static_cast<Backend2DProvider*>(self)->createSimulation(Simulation2DClient::Settings::fromC(*options)).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPhysics2DBackend2DTable& getTable() noexcept {
        static constexpr HaylenPhysics2DBackend2DTable table{.getName = &Backend2DProvider::getNameEntry, .getCapabilities = &Backend2DProvider::getCapabilitiesEntry, .createSimulation = &Backend2DProvider::createSimulationEntry};
        return table;
    }
};

} // namespace haylen::physics2d
