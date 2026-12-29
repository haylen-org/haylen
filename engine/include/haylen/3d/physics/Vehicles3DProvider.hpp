// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `5e5f390ac91ede9417a5f2b3a80d77b4d5b1052354d7e2820f9e5dc34ac4aa67`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/physics/Vehicles3DClient.hpp"
#include "haylen/3d/physics/WheeledVehicleMotion3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics3d {

// The base of an implementation of `haylen.physics3d.Vehicles3D`, whose object fills the table of the contract with the functions of the class.
class Vehicles3DProvider {
  public:
    virtual ~Vehicles3DProvider() = default;

    Vehicles3DProvider(const Vehicles3DProvider&) = delete;
    Vehicles3DProvider& operator=(const Vehicles3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Vehicles3DClient getClient() noexcept {
        return Vehicles3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Vehicles3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Vehicles3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Vehicles3DClient getInner() const noexcept {
        return Vehicles3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual Vehicles3DClient::WheeledOptions getDefaultWheeledOptions() noexcept = 0;
    [[nodiscard]] virtual Vehicles3DClient::TrackedOptions getDefaultTrackedOptions() noexcept = 0;
    virtual HaylenHandle addWheeled(HaylenHandle world, HaylenOwner owner, const Vehicles3DClient::WheeledOptions& options) = 0;
    virtual HaylenHandle addTracked(HaylenHandle world, HaylenOwner owner, const Vehicles3DClient::TrackedOptions& options) = 0;
    virtual void remove(HaylenHandle world, HaylenHandle vehicle) = 0;
    virtual void listVehicles(HaylenHandle world, HaylenSink vehicles) = 0;
    [[nodiscard]] virtual Vehicles3DClient::VehicleOfWorld findOfNode(std::uint64_t tree, std::uint64_t node) = 0;
    [[nodiscard]] virtual Vehicles3DClient::Kind getKind(HaylenHandle world, HaylenHandle vehicle) = 0;
    [[nodiscard]] virtual Vehicles3DClient::Input getInput(HaylenHandle world, HaylenHandle vehicle) = 0;
    virtual void setInput(HaylenHandle world, HaylenHandle vehicle, const Vehicles3DClient::Input& input) = 0;
    [[nodiscard]] virtual float getSteering(HaylenHandle world, HaylenHandle vehicle) = 0;
    [[nodiscard]] virtual float getEngineRPM(HaylenHandle world, HaylenHandle vehicle) = 0;
    [[nodiscard]] virtual std::int32_t getGear(HaylenHandle world, HaylenHandle vehicle) = 0;
    virtual void setGear(HaylenHandle world, HaylenHandle vehicle, std::int32_t gear) = 0;
    [[nodiscard]] virtual std::uint64_t getWheelCount(HaylenHandle world, HaylenHandle vehicle) = 0;
    [[nodiscard]] virtual WheeledVehicleMotion3DClient::WheelState getWheel(HaylenHandle world, HaylenHandle vehicle, std::uint64_t index) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle world, HaylenHandle vehicle) = 0;
    [[nodiscard]] virtual Vehicles3DClient::VehicleOfWorld fromInstance(HaylenInstance instance) = 0;

  protected:
    Vehicles3DProvider() = default;

  private:
    HaylenObject inner{};

    static void getDefaultWheeledOptionsEntry(void* self, HaylenPhysics3DVehicles3DWheeledOptions* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Vehicles3DClient::kName, "getDefaultWheeledOptions", {}}, [&]() noexcept { *result = Vehicles3DClient::WheeledOptions::toC(static_cast<Vehicles3DProvider*>(self)->getDefaultWheeledOptions()); });
    }

    static void getDefaultTrackedOptionsEntry(void* self, HaylenPhysics3DVehicles3DTrackedOptions* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Vehicles3DClient::kName, "getDefaultTrackedOptions", {}}, [&]() noexcept { *result = Vehicles3DClient::TrackedOptions::toC(static_cast<Vehicles3DProvider*>(self)->getDefaultTrackedOptions()); });
    }

    static HaylenResult addWheeledEntry(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics3DVehicles3DWheeledOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles3DClient::kName, "addWheeled", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_VEHICLES3D_WHEELED_OPTIONS_TYPE, "haylen.physics3d.Vehicles3D.WheeledOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Vehicles3DProvider*>(self)->getKnownChains(), Vehicles3DClient::kName, "addWheeled");
            *result = static_cast<Vehicles3DProvider*>(self)->addWheeled(world, owner, Vehicles3DClient::WheeledOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult addTrackedEntry(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics3DVehicles3DTrackedOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles3DClient::kName, "addTracked", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_VEHICLES3D_TRACKED_OPTIONS_TYPE, "haylen.physics3d.Vehicles3D.TrackedOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Vehicles3DProvider*>(self)->getKnownChains(), Vehicles3DClient::kName, "addTracked");
            *result = static_cast<Vehicles3DProvider*>(self)->addTracked(world, owner, Vehicles3DClient::TrackedOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle world, HaylenHandle vehicle, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles3DClient::kName, "remove", {}}, [&] { static_cast<Vehicles3DProvider*>(self)->remove(world, vehicle); });
    }

    static HaylenResult listVehiclesEntry(void* self, HaylenHandle world, HaylenSink vehicles, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles3DClient::kName, "listVehicles", {}}, [&] { static_cast<Vehicles3DProvider*>(self)->listVehicles(world, vehicles); });
    }

    static HaylenResult findOfNodeEntry(void* self, uint64_t tree, uint64_t node, HaylenPhysics3DVehicles3DVehicleOfWorld* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles3DClient::kName, "findOfNode", {}}, [&] { *result = Vehicles3DClient::VehicleOfWorld::toC(static_cast<Vehicles3DProvider*>(self)->findOfNode(tree, node)); });
    }

    static HaylenResult getKindEntry(void* self, HaylenHandle world, HaylenHandle vehicle, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles3DClient::kName, "getKind", {}}, [&] { *result = static_cast<std::uint32_t>(static_cast<Vehicles3DProvider*>(self)->getKind(world, vehicle)); });
    }

    static HaylenResult getInputEntry(void* self, HaylenHandle world, HaylenHandle vehicle, HaylenPhysics3DVehicles3DInput* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles3DClient::kName, "getInput", {}}, [&] { *result = Vehicles3DClient::Input::toC(static_cast<Vehicles3DProvider*>(self)->getInput(world, vehicle)); });
    }

    static HaylenResult setInputEntry(void* self, HaylenHandle world, HaylenHandle vehicle, const HaylenPhysics3DVehicles3DInput* input, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles3DClient::kName, "setInput", {{input == nullptr ? nullptr : &input->header, HAYLEN_PHYSICS3D_VEHICLES3D_INPUT_TYPE, "haylen.physics3d.Vehicles3D.Input"}}}, [&] {
            haylen::core::ContractChain::requireKnown(input->header.next, static_cast<Vehicles3DProvider*>(self)->getKnownChains(), Vehicles3DClient::kName, "setInput");
            static_cast<Vehicles3DProvider*>(self)->setInput(world, vehicle, Vehicles3DClient::Input::fromC(*input));
        });
        // clang-format on
    }

    static HaylenResult getSteeringEntry(void* self, HaylenHandle world, HaylenHandle vehicle, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles3DClient::kName, "getSteering", {}}, [&] { *result = static_cast<Vehicles3DProvider*>(self)->getSteering(world, vehicle); });
    }

    static HaylenResult getEngineRPMEntry(void* self, HaylenHandle world, HaylenHandle vehicle, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles3DClient::kName, "getEngineRPM", {}}, [&] { *result = static_cast<Vehicles3DProvider*>(self)->getEngineRPM(world, vehicle); });
    }

    static HaylenResult getGearEntry(void* self, HaylenHandle world, HaylenHandle vehicle, int32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles3DClient::kName, "getGear", {}}, [&] { *result = static_cast<Vehicles3DProvider*>(self)->getGear(world, vehicle); });
    }

    static HaylenResult setGearEntry(void* self, HaylenHandle world, HaylenHandle vehicle, int32_t gear, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles3DClient::kName, "setGear", {}}, [&] { static_cast<Vehicles3DProvider*>(self)->setGear(world, vehicle, gear); });
    }

    static HaylenResult getWheelCountEntry(void* self, HaylenHandle world, HaylenHandle vehicle, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles3DClient::kName, "getWheelCount", {}}, [&] { *result = static_cast<Vehicles3DProvider*>(self)->getWheelCount(world, vehicle); });
    }

    static HaylenResult getWheelEntry(void* self, HaylenHandle world, HaylenHandle vehicle, uint64_t index, HaylenPhysics3DWheeledVehicleMotion3DWheelState* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles3DClient::kName, "getWheel", {}}, [&] { *result = WheeledVehicleMotion3DClient::WheelState::toC(static_cast<Vehicles3DProvider*>(self)->getWheel(world, vehicle, index)); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle world, HaylenHandle vehicle, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles3DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Vehicles3DProvider*>(self)->getInstance(world, vehicle); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenPhysics3DVehicles3DVehicleOfWorld* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Vehicles3DClient::kName, "fromInstance", {}}, [&] { *result = Vehicles3DClient::VehicleOfWorld::toC(static_cast<Vehicles3DProvider*>(self)->fromInstance(instance)); });
    }

    [[nodiscard]] static const HaylenPhysics3DVehicles3DTable& getTable() noexcept {
        static constexpr HaylenPhysics3DVehicles3DTable table{.getDefaultWheeledOptions = &Vehicles3DProvider::getDefaultWheeledOptionsEntry, .getDefaultTrackedOptions = &Vehicles3DProvider::getDefaultTrackedOptionsEntry, .addWheeled = &Vehicles3DProvider::addWheeledEntry, .addTracked = &Vehicles3DProvider::addTrackedEntry, .remove = &Vehicles3DProvider::removeEntry, .listVehicles = &Vehicles3DProvider::listVehiclesEntry, .findOfNode = &Vehicles3DProvider::findOfNodeEntry, .getKind = &Vehicles3DProvider::getKindEntry, .getInput = &Vehicles3DProvider::getInputEntry, .setInput = &Vehicles3DProvider::setInputEntry, .getSteering = &Vehicles3DProvider::getSteeringEntry, .getEngineRPM = &Vehicles3DProvider::getEngineRPMEntry, .getGear = &Vehicles3DProvider::getGearEntry, .setGear = &Vehicles3DProvider::setGearEntry, .getWheelCount = &Vehicles3DProvider::getWheelCountEntry, .getWheel = &Vehicles3DProvider::getWheelEntry, .getInstance = &Vehicles3DProvider::getInstanceEntry, .fromInstance = &Vehicles3DProvider::fromInstanceEntry};
        return table;
    }
};

} // namespace haylen::physics3d
