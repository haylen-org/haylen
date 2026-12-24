// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `a7141613c254ab56ef714118c530fbc8af152220979db415475528b0142c540e`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/physics/WheeledVehicleMotion3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics3d {

// The base of an implementation of `haylen.physics3d.WheeledVehicleMotion3D`, whose object fills the table of the contract with the functions of the class.
class WheeledVehicleMotion3DProvider {
  public:
    virtual ~WheeledVehicleMotion3DProvider() = default;

    WheeledVehicleMotion3DProvider(const WheeledVehicleMotion3DProvider&) = delete;
    WheeledVehicleMotion3DProvider& operator=(const WheeledVehicleMotion3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] WheeledVehicleMotion3DClient getClient() noexcept {
        return WheeledVehicleMotion3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static WheeledVehicleMotion3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<WheeledVehicleMotion3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void setInput(const WheeledVehicleMotion3DClient::Input& value) = 0;
    [[nodiscard]] virtual float getEngineRPM() noexcept = 0;
    [[nodiscard]] virtual std::int32_t getGear() noexcept = 0;
    virtual void setGear(std::int32_t value) noexcept = 0;
    [[nodiscard]] virtual WheeledVehicleMotion3DClient::WheelState getWheel(std::uint64_t index) noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    WheeledVehicleMotion3DProvider() = default;

  private:
    static HaylenResult setInputEntry(void* self, const HaylenPhysics3DWheeledVehicleMotion3DInput* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, WheeledVehicleMotion3DClient::kName, "setInput", {{value == nullptr ? nullptr : &value->header, HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_INPUT_TYPE, "haylen.physics3d.WheeledVehicleMotion3D.Input"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<WheeledVehicleMotion3DProvider*>(self)->getKnownChains(), WheeledVehicleMotion3DClient::kName, "setInput");
            static_cast<WheeledVehicleMotion3DProvider*>(self)->setInput(WheeledVehicleMotion3DClient::Input::fromC(*value));
        });
        // clang-format on
    }

    static float getEngineRPMEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<WheeledVehicleMotion3DProvider*>(self)->getEngineRPM(); });
    }

    static int32_t getGearEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<WheeledVehicleMotion3DProvider*>(self)->getGear(); });
    }

    static void setGearEntry(void* self, int32_t value) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<WheeledVehicleMotion3DProvider*>(self)->setGear(value); });
    }

    static void getWheelEntry(void* self, uint64_t index, HaylenPhysics3DWheeledVehicleMotion3DWheelState* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = WheeledVehicleMotion3DClient::WheelState::toC(static_cast<WheeledVehicleMotion3DProvider*>(self)->getWheel(index)); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<WheeledVehicleMotion3DProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPhysics3DWheeledVehicleMotion3DTable& getTable() noexcept {
        static constexpr HaylenPhysics3DWheeledVehicleMotion3DTable table{.setInput = &WheeledVehicleMotion3DProvider::setInputEntry, .getEngineRPM = &WheeledVehicleMotion3DProvider::getEngineRPMEntry, .getGear = &WheeledVehicleMotion3DProvider::getGearEntry, .setGear = &WheeledVehicleMotion3DProvider::setGearEntry, .getWheel = &WheeledVehicleMotion3DProvider::getWheelEntry, .release = &WheeledVehicleMotion3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::physics3d
