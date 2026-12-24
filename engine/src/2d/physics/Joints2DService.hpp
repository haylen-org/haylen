#pragma once

#include <optional>

#include "2d/physics/ServiceTypes2D.hpp"
#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/Joints2DClient.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Vec2.hpp"
#include "physics/JointsService.hpp"

namespace haylen::physics2d {

class Bodies2DService;
class Worlds2DService;

// The provider of `haylen.physics2d.Joints2D`, through which plugins add joints between the bodies of the 2D worlds, such as the bodies of nodes, read them and drive them. A number that a joint of another type has fails with the sentence of `Joint2D` that names the types that have it.
class Joints2DService final : public physics::JointsService<ServiceTypes2D> {
  public:
    Joints2DService(Worlds2DService& worlds, Bodies2DService& bodies) noexcept;

    void listJoints(HaylenHandle world, HaylenHandle body, HaylenSink joints) override;
    [[nodiscard]] float getValue(HaylenHandle world, HaylenHandle joint, Simulation2DClient::JointValue which) override;
    void setValue(HaylenHandle world, HaylenHandle joint, Simulation2DClient::JointValue which, float value) override;
    [[nodiscard]] math::Vec2 getVector(HaylenHandle world, HaylenHandle joint, Simulation2DClient::JointVector which) override;
    void setVector(HaylenHandle world, HaylenHandle joint, Simulation2DClient::JointVector which, math::Vec2 value) override;
    [[nodiscard]] Simulation2DClient::Motor getMotor(HaylenHandle world, HaylenHandle joint) override;
    void setMotor(HaylenHandle world, HaylenHandle joint, const Simulation2DClient::Motor& motor) override;
    [[nodiscard]] Simulation2DClient::Spring getSpring(HaylenHandle world, HaylenHandle joint) override;
    void setSpring(HaylenHandle world, HaylenHandle joint, const Simulation2DClient::Spring& spring) override;
    [[nodiscard]] Simulation2DClient::Spring getConstraintSpring(HaylenHandle world, HaylenHandle joint) override;
    void setConstraintSpring(HaylenHandle world, HaylenHandle joint, const Simulation2DClient::Spring& spring) override;

  private:
    [[nodiscard]] Joint2D::Options toOptions(World2D& world, const Joints2DClient::Options& options) const override;
    [[nodiscard]] static Joint2D::Motor toMotor(const Simulation2DClient::Motor& motor);

    // The break limit of the engine, where the infinity of the contract is no limit.
    [[nodiscard]] static std::optional<float> toLimit(float value) noexcept;
};

} // namespace haylen::physics2d
