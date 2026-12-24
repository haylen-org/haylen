// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `9ab31fdfc5fd675c079c1467ac6f13bb9747df612852b24e0be08489a3ac6694`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/physics/TrackedVehicleMotion3DClient.hpp"
#include "haylen/3d/physics/WheeledVehicleMotion3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics3d {

// The base of an implementation of `haylen.physics3d.TrackedVehicleMotion3D`, whose object fills the table of the contract with the functions of the class.
class TrackedVehicleMotion3DProvider {
  public:
    virtual ~TrackedVehicleMotion3DProvider() = default;

    TrackedVehicleMotion3DProvider(const TrackedVehicleMotion3DProvider&) = delete;
    TrackedVehicleMotion3DProvider& operator=(const TrackedVehicleMotion3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TrackedVehicleMotion3DClient getClient() noexcept {
        return TrackedVehicleMotion3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TrackedVehicleMotion3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TrackedVehicleMotion3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void setInput(const TrackedVehicleMotion3DClient::Input& value) = 0;
    [[nodiscard]] virtual float getEngineRPM() noexcept = 0;
    [[nodiscard]] virtual std::int32_t getGear() noexcept = 0;
    virtual void setGear(std::int32_t value) noexcept = 0;
    [[nodiscard]] virtual WheeledVehicleMotion3DClient::WheelState getWheel(std::uint64_t index) noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    TrackedVehicleMotion3DProvider() = default;

  private:
    static HaylenResult setInputEntry(void* self, const HaylenPhysics3DTrackedVehicleMotion3DInput* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, TrackedVehicleMotion3DClient::kName, "setInput", {{value == nullptr ? nullptr : &value->header, HAYLEN_PHYSICS3D_TRACKED_VEHICLE_MOTION3D_INPUT_TYPE, "haylen.physics3d.TrackedVehicleMotion3D.Input"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<TrackedVehicleMotion3DProvider*>(self)->getKnownChains(), TrackedVehicleMotion3DClient::kName, "setInput");
            static_cast<TrackedVehicleMotion3DProvider*>(self)->setInput(TrackedVehicleMotion3DClient::Input::fromC(*value));
        });
        // clang-format on
    }

    static float getEngineRPMEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<TrackedVehicleMotion3DProvider*>(self)->getEngineRPM(); });
    }

    static int32_t getGearEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<TrackedVehicleMotion3DProvider*>(self)->getGear(); });
    }

    static void setGearEntry(void* self, int32_t value) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<TrackedVehicleMotion3DProvider*>(self)->setGear(value); });
    }

    static void getWheelEntry(void* self, uint64_t index, HaylenPhysics3DWheeledVehicleMotion3DWheelState* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = WheeledVehicleMotion3DClient::WheelState::toC(static_cast<TrackedVehicleMotion3DProvider*>(self)->getWheel(index)); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<TrackedVehicleMotion3DProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPhysics3DTrackedVehicleMotion3DTable& getTable() noexcept {
        static constexpr HaylenPhysics3DTrackedVehicleMotion3DTable table{.setInput = &TrackedVehicleMotion3DProvider::setInputEntry, .getEngineRPM = &TrackedVehicleMotion3DProvider::getEngineRPMEntry, .getGear = &TrackedVehicleMotion3DProvider::getGearEntry, .setGear = &TrackedVehicleMotion3DProvider::setGearEntry, .getWheel = &TrackedVehicleMotion3DProvider::getWheelEntry, .release = &TrackedVehicleMotion3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::physics3d
