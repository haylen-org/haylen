#pragma once

#include <cstdint>
#include <optional>

#include "3d/physics/ServiceTypes3D.hpp"
#include "haylen/3d/physics/Joint.hpp"
#include "haylen/3d/physics/Joints3DClient.hpp"
#include "haylen/3d/physics/Simulation.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "physics/JointsService.hpp"

namespace haylen::physics3d {

class Bodies3DService;
class World;
class Worlds3DService;

// The provider of `haylen.physics3d.Joints3D`, through which plugins add joints between the bodies of the 3D worlds, such as the bodies of nodes, read them and drive them. A number that a joint of another type has fails with the sentence of `Joint` that names the types that have it.
class Joints3DService final : public physics::JointsService<ServiceTypes3D> {
  public:
    Joints3DService(Worlds3DService& worlds, Bodies3DService& bodies) noexcept;

    void listJoints(HaylenHandle world, HaylenHandle body, HaylenSink joints) override;
    [[nodiscard]] bool isEnabled(HaylenHandle world, HaylenHandle joint) override;
    void enable(HaylenHandle world, HaylenHandle joint) override;
    void disable(HaylenHandle world, HaylenHandle joint) override;
    [[nodiscard]] std::int32_t getPriority(HaylenHandle world, HaylenHandle joint) override;
    void setPriority(HaylenHandle world, HaylenHandle joint, std::int32_t priority) override;
    [[nodiscard]] Joints3DClient::BreakLimits getBreakLimits(HaylenHandle world, HaylenHandle joint) override;
    void setBreakLimits(HaylenHandle world, HaylenHandle joint, const Joints3DClient::BreakLimits& limits) override;
    [[nodiscard]] float getValue(HaylenHandle world, HaylenHandle joint, Simulation3DClient::JointValue which) override;
    void setValue(HaylenHandle world, HaylenHandle joint, Simulation3DClient::JointValue which, float value) override;
    [[nodiscard]] Simulation3DClient::Spring getLimitSpring(HaylenHandle world, HaylenHandle joint) override;
    void setLimitSpring(HaylenHandle world, HaylenHandle joint, const Simulation3DClient::Spring& spring) override;
    [[nodiscard]] Simulation3DClient::Motor getMotor(HaylenHandle world, HaylenHandle joint, Simulation3DClient::MotorSlot slot) override;
    void setMotor(HaylenHandle world, HaylenHandle joint, Simulation3DClient::MotorSlot slot, const Simulation3DClient::Motor& motor) override;
    [[nodiscard]] math::Quat getTargetRotation(HaylenHandle world, HaylenHandle joint) override;
    void setTargetRotation(HaylenHandle world, HaylenHandle joint, math::Quat rotation) override;
    [[nodiscard]] math::Vec3 getTargetAngularVelocity(HaylenHandle world, HaylenHandle joint) override;
    void setTargetAngularVelocity(HaylenHandle world, HaylenHandle joint, math::Vec3 velocity) override;
    [[nodiscard]] Simulation3DClient::AxisSettings getAxis(HaylenHandle world, HaylenHandle joint, Simulation3DClient::JointAxis axis) override;
    void setAxis(HaylenHandle world, HaylenHandle joint, Simulation3DClient::JointAxis axis, const Simulation3DClient::AxisSettings& settings) override;

  private:
    [[nodiscard]] static bool holds(const Simulation& simulation, Simulation::JointId joint, Simulation::BodyId body);
    [[nodiscard]] Joint::Options toOptions(World& world, const Joints3DClient::Options& options) const override;

    // Throw `core::ContractError` with `HAYLEN_RESULT_UNSUPPORTED` for a value of an enum that the engine does not know, before the settings convert.
    static void check(const Simulation3DClient::Spring& spring);
    static void check(const Simulation3DClient::Motor& motor);
    static void check(const Simulation3DClient::AxisSettings& settings);

    // The break limit of the engine, where the 0 of the contract is no limit.
    [[nodiscard]] static std::optional<float> toLimit(float value) noexcept;
};

} // namespace haylen::physics3d
