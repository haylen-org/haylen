// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `3903e18061fb717923ab12238316cb42b8c4995b86a79f12dde62798b65f5ac1`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/physics/Vehicles2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics2d {

// The base of an implementation of `haylen.physics2d.Vehicles2D`, whose object fills the table of the contract with the functions of the class.
class Vehicles2DProvider {
  public:
    virtual ~Vehicles2DProvider() = default;

    Vehicles2DProvider(const Vehicles2DProvider&) = delete;
    Vehicles2DProvider& operator=(const Vehicles2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Vehicles2DClient getClient() noexcept {
        return Vehicles2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Vehicles2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Vehicles2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Vehicles2DClient getInner() const noexcept {
        return Vehicles2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual Vehicles2DClient::Options getDefaultOptions() noexcept = 0;
    [[nodiscard]] virtual Vehicles2DClient::TopDownOptions getDefaultTopDownOptions() noexcept = 0;
    virtual HaylenHandle add(HaylenHandle world, HaylenOwner owner, const Vehicles2DClient::Options& options) = 0;
    virtual HaylenHandle addTopDown(HaylenHandle world, HaylenOwner owner, const Vehicles2DClient::TopDownOptions& options) = 0;
    virtual void remove(HaylenHandle world, HaylenHandle vehicle) = 0;
    virtual void listVehicles(HaylenHandle world, HaylenSink vehicles) = 0;
    [[nodiscard]] virtual Vehicles2DClient::Kind getKind(HaylenHandle world, HaylenHandle vehicle) = 0;
    [[nodiscard]] virtual Vehicles2DClient::Input getInput(HaylenHandle world, HaylenHandle vehicle) = 0;
    virtual void setInput(HaylenHandle world, HaylenHandle vehicle, const Vehicles2DClient::Input& input) = 0;
    [[nodiscard]] virtual Vehicles2DClient::State getState(HaylenHandle world, HaylenHandle vehicle) = 0;
    [[nodiscard]] virtual Vehicles2DClient::Wheels getWheels(HaylenHandle world, HaylenHandle vehicle) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle world, HaylenHandle vehicle) = 0;
    [[nodiscard]] virtual Vehicles2DClient::VehicleOfWorld fromInstance(HaylenInstance instance) = 0;

  protected:
    Vehicles2DProvider() = default;

  private:
    HaylenObject inner{};

    static void getDefaultOptionsEntry(void* self, HaylenPhysics2DVehicles2DOptions* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Vehicles2DClient::kName, "getDefaultOptions", {}}, [&]() noexcept { *result = Vehicles2DClient::Options::toC(static_cast<Vehicles2DProvider*>(self)->getDefaultOptions()); });
    }

    static void getDefaultTopDownOptionsEntry(void* self, HaylenPhysics2DVehicles2DTopDownOptions* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Vehicles2DClient::kName, "getDefaultTopDownOptions", {}}, [&]() noexcept { *result = Vehicles2DClient::TopDownOptions::toC(static_cast<Vehicles2DProvider*>(self)->getDefaultTopDownOptions()); });
    }

    static HaylenResult addEntry(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics2DVehicles2DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles2DClient::kName, "add", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_VEHICLES2D_OPTIONS_TYPE, "haylen.physics2d.Vehicles2D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Vehicles2DProvider*>(self)->getKnownChains(), Vehicles2DClient::kName, "add");
            *result = static_cast<Vehicles2DProvider*>(self)->add(world, owner, Vehicles2DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult addTopDownEntry(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics2DVehicles2DTopDownOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles2DClient::kName, "addTopDown", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_VEHICLES2D_TOP_DOWN_OPTIONS_TYPE, "haylen.physics2d.Vehicles2D.TopDownOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Vehicles2DProvider*>(self)->getKnownChains(), Vehicles2DClient::kName, "addTopDown");
            *result = static_cast<Vehicles2DProvider*>(self)->addTopDown(world, owner, Vehicles2DClient::TopDownOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle world, HaylenHandle vehicle, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles2DClient::kName, "remove", {}}, [&] { static_cast<Vehicles2DProvider*>(self)->remove(world, vehicle); });
    }

    static HaylenResult listVehiclesEntry(void* self, HaylenHandle world, HaylenSink vehicles, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles2DClient::kName, "listVehicles", {}}, [&] { static_cast<Vehicles2DProvider*>(self)->listVehicles(world, vehicles); });
    }

    static HaylenResult getKindEntry(void* self, HaylenHandle world, HaylenHandle vehicle, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles2DClient::kName, "getKind", {}}, [&] { *result = static_cast<std::uint32_t>(static_cast<Vehicles2DProvider*>(self)->getKind(world, vehicle)); });
    }

    static HaylenResult getInputEntry(void* self, HaylenHandle world, HaylenHandle vehicle, HaylenPhysics2DVehicles2DInput* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles2DClient::kName, "getInput", {}}, [&] { *result = Vehicles2DClient::Input::toC(static_cast<Vehicles2DProvider*>(self)->getInput(world, vehicle)); });
    }

    static HaylenResult setInputEntry(void* self, HaylenHandle world, HaylenHandle vehicle, const HaylenPhysics2DVehicles2DInput* input, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles2DClient::kName, "setInput", {{input == nullptr ? nullptr : &input->header, HAYLEN_PHYSICS2D_VEHICLES2D_INPUT_TYPE, "haylen.physics2d.Vehicles2D.Input"}}}, [&] {
            haylen::core::ContractChain::requireKnown(input->header.next, static_cast<Vehicles2DProvider*>(self)->getKnownChains(), Vehicles2DClient::kName, "setInput");
            static_cast<Vehicles2DProvider*>(self)->setInput(world, vehicle, Vehicles2DClient::Input::fromC(*input));
        });
        // clang-format on
    }

    static HaylenResult getStateEntry(void* self, HaylenHandle world, HaylenHandle vehicle, HaylenPhysics2DVehicles2DState* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles2DClient::kName, "getState", {}}, [&] { *result = Vehicles2DClient::State::toC(static_cast<Vehicles2DProvider*>(self)->getState(world, vehicle)); });
    }

    static HaylenResult getWheelsEntry(void* self, HaylenHandle world, HaylenHandle vehicle, HaylenPhysics2DVehicles2DWheels* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles2DClient::kName, "getWheels", {}}, [&] { *result = Vehicles2DClient::Wheels::toC(static_cast<Vehicles2DProvider*>(self)->getWheels(world, vehicle)); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle world, HaylenHandle vehicle, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles2DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Vehicles2DProvider*>(self)->getInstance(world, vehicle); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenPhysics2DVehicles2DVehicleOfWorld* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles2DClient::kName, "fromInstance", {}}, [&] { *result = Vehicles2DClient::VehicleOfWorld::toC(static_cast<Vehicles2DProvider*>(self)->fromInstance(instance)); });
    }

    [[nodiscard]] static const HaylenPhysics2DVehicles2DTable& getTable() noexcept {
        static constexpr HaylenPhysics2DVehicles2DTable table{.getDefaultOptions = &Vehicles2DProvider::getDefaultOptionsEntry, .getDefaultTopDownOptions = &Vehicles2DProvider::getDefaultTopDownOptionsEntry, .add = &Vehicles2DProvider::addEntry, .addTopDown = &Vehicles2DProvider::addTopDownEntry, .remove = &Vehicles2DProvider::removeEntry, .listVehicles = &Vehicles2DProvider::listVehiclesEntry, .getKind = &Vehicles2DProvider::getKindEntry, .getInput = &Vehicles2DProvider::getInputEntry, .setInput = &Vehicles2DProvider::setInputEntry, .getState = &Vehicles2DProvider::getStateEntry, .getWheels = &Vehicles2DProvider::getWheelsEntry, .getInstance = &Vehicles2DProvider::getInstanceEntry, .fromInstance = &Vehicles2DProvider::fromInstanceEntry};
        return table;
    }
};

} // namespace haylen::physics2d
