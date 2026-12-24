#pragma once

#include <vector>

#include "2d/physics/ServiceTypes2D.hpp"
#include "haylen/2d/physics/TopDownVehicle2D.hpp"
#include "haylen/2d/physics/Vehicle2D.hpp"
#include "haylen/2d/physics/Vehicles2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "physics/VehiclesService.hpp"

namespace haylen::physics2d {

class Worlds2DService;

// The provider of `haylen.physics2d.Vehicles2D`, through which plugins add vehicles seen from the side and from above to the 2D worlds, find those that scripts and C++ made, and drive them.
class Vehicles2DService final : public physics::VehiclesService<ServiceTypes2D> {
  public:
    explicit Vehicles2DService(Worlds2DService& worldsService) noexcept;

    [[nodiscard]] Vehicles2DClient::Options getDefaultOptions() noexcept override;
    [[nodiscard]] Vehicles2DClient::TopDownOptions getDefaultTopDownOptions() noexcept override;
    [[nodiscard]] HaylenHandle add(HaylenHandle world, HaylenOwner owner, const Vehicles2DClient::Options& options) override;
    [[nodiscard]] HaylenHandle addTopDown(HaylenHandle world, HaylenOwner owner, const Vehicles2DClient::TopDownOptions& options) override;
    [[nodiscard]] Vehicles2DClient::Input getInput(HaylenHandle world, HaylenHandle vehicle) override;
    void setInput(HaylenHandle world, HaylenHandle vehicle, const Vehicles2DClient::Input& input) override;
    [[nodiscard]] Vehicles2DClient::State getState(HaylenHandle world, HaylenHandle vehicle) override;
    [[nodiscard]] Vehicles2DClient::Wheels getWheels(HaylenHandle world, HaylenHandle vehicle) override;

  private:
    void collect(const PhysicsWorld2D& world, std::vector<Vehicle>& vehicles) const override;

    static Vehicles2DClient::Input readInput(const Vehicle2D& vehicle) noexcept;
    static Vehicles2DClient::Input readInput(const TopDownVehicle2D& vehicle) noexcept;
    static void drive(Vehicle2D& vehicle, const Vehicles2DClient::Input& input);
    static void drive(TopDownVehicle2D& vehicle, const Vehicles2DClient::Input& input);
    static Vehicles2DClient::State readState(const Vehicle2D& vehicle);
    static Vehicles2DClient::State readState(const TopDownVehicle2D& vehicle);
};

} // namespace haylen::physics2d
