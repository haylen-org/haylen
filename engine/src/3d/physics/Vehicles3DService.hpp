#pragma once

#include <cstdint>
#include <vector>

#include "3d/physics/ContractTypes3D.hpp"
#include "3d/physics/ServiceTypes3D.hpp"
#include "haylen/3d/physics/TrackedVehicle3D.hpp"
#include "haylen/3d/physics/Vehicles3DClient.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/3d/physics/WheeledVehicleMotion3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "physics/VehiclesService.hpp"

namespace haylen::physics3d {

class Physics3DPlugin;
class Shapes3DService;
class Worlds3DService;

// The provider of `haylen.physics3d.Vehicles3D`, through which plugins add vehicles on wheels and on tracks to the 3D worlds, find those that scripts, C++ and nodes made, and drive them. The input of the vehicle of a node goes through its component, which keeps it as it builds the vehicle again.
class Vehicles3DService final : public physics::VehiclesService<ServiceTypes3D> {
  public:
    Vehicles3DService(Physics3DPlugin& owner, Worlds3DService& worldsService, Shapes3DService& lender) noexcept;

    [[nodiscard]] Vehicles3DClient::WheeledOptions getDefaultWheeledOptions() noexcept override;
    [[nodiscard]] Vehicles3DClient::TrackedOptions getDefaultTrackedOptions() noexcept override;
    [[nodiscard]] HaylenHandle addWheeled(HaylenHandle world, HaylenOwner owner, const Vehicles3DClient::WheeledOptions& options) override;
    [[nodiscard]] HaylenHandle addTracked(HaylenHandle world, HaylenOwner owner, const Vehicles3DClient::TrackedOptions& options) override;
    void remove(HaylenHandle world, HaylenHandle vehicle) override;
    [[nodiscard]] Vehicles3DClient::VehicleOfWorld findOfNode(std::uint64_t tree, std::uint64_t node) override;
    [[nodiscard]] Vehicles3DClient::Input getInput(HaylenHandle world, HaylenHandle vehicle) override;
    void setInput(HaylenHandle world, HaylenHandle vehicle, const Vehicles3DClient::Input& input) override;
    [[nodiscard]] float getSteering(HaylenHandle world, HaylenHandle vehicle) override;
    [[nodiscard]] float getEngineRPM(HaylenHandle world, HaylenHandle vehicle) override;
    [[nodiscard]] std::int32_t getGear(HaylenHandle world, HaylenHandle vehicle) override;
    void setGear(HaylenHandle world, HaylenHandle vehicle, std::int32_t gear) override;
    [[nodiscard]] std::uint64_t getWheelCount(HaylenHandle world, HaylenHandle vehicle) override;
    [[nodiscard]] WheeledVehicleMotion3DClient::WheelState getWheel(HaylenHandle world, HaylenHandle vehicle, std::uint64_t index) override;

  private:
    void collect(const World& world, std::vector<Vehicle>& vehicles) const override;

    // Returns the node whose component built the vehicle, or no node.
    [[nodiscard]] nodes3d::Node3D findNode(HaylenHandle world, HaylenHandle vehicle) const;

    static Vehicles3DClient::Input toContract(const WheeledVehicle3D::Input& input) noexcept;
    static Vehicles3DClient::Input toContract(const TrackedVehicle3D::Input& input) noexcept;
    static void drive(WheeledVehicle3D& vehicle, const Vehicles3DClient::Input& input);
    static void drive(TrackedVehicle3D& vehicle, const Vehicles3DClient::Input& input);

    Physics3DPlugin& plugin;
    Shapes3DService& shapes;

    // The default options and the lists that cross with them, which a caller reads after the call, such as the ratios of the gears.
    WheeledVehicle3D::Options wheeledDefaults{.wheels = {WheeledVehicle3D::Wheel{}}, .differentials = {WheeledVehicle3D::Differential{}}, .antiRollBars = {WheeledVehicle3D::AntiRollBar{}}};
    TrackedVehicle3D::Options trackedDefaults{.wheels = {TrackedVehicle3D::Wheel{}}};
    ContractTypes3D::WheeledLists wheeledLists;
    ContractTypes3D::TrackedLists trackedLists;
};

} // namespace haylen::physics3d
