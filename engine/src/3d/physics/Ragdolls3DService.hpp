#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/physics/BodyTransform3D.hpp"
#include "haylen/3d/physics/Ragdolls3DClient.hpp"
#include "haylen/3d/physics/Ragdolls3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "physics/OwnedHelpers.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::physics3d {

class Bodies3DService;
class Ragdoll3D;
class Shapes3DService;
class Worlds3DService;

// The provider of `haylen.physics3d.Ragdolls3D`, through which plugins add ragdolls to the 3D worlds, find those that scripts and C++ made, pose and drive them and join them to the animators of nodes. A ragdoll is named by the body of its root part.
class Ragdolls3DService final : public Ragdolls3DProvider {
  public:
    Ragdolls3DService(Worlds3DService& made, Bodies3DService& held, Shapes3DService& lender) noexcept;

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Destroys the ragdolls of plugins once the plugin stops.
    void stop();

    [[nodiscard]] Ragdolls3DClient::Options getDefaultOptions() noexcept override;
    [[nodiscard]] HaylenHandle add(HaylenHandle world, HaylenOwner owner, const Ragdolls3DClient::Options& options) override;
    void remove(HaylenHandle world, HaylenHandle ragdoll) override;
    void listRagdolls(HaylenHandle world, HaylenSink ragdolls) override;
    [[nodiscard]] HaylenHandle findOfBody(HaylenHandle world, HaylenHandle body) override;
    [[nodiscard]] std::uint64_t getPartCount(HaylenHandle world, HaylenHandle ragdoll) override;
    [[nodiscard]] Ragdolls3DClient::PartState getPart(HaylenHandle world, HaylenHandle ragdoll, std::uint64_t index) override;
    void getBones(HaylenHandle world, HaylenHandle ragdoll, HaylenSink bones) override;
    void setPose(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values, const BodyTransform3D& placement) override;
    void moveToPose(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values, const BodyTransform3D& placement, float seconds) override;
    void driveToPose(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values) override;
    [[nodiscard]] BodyTransform3D readPose(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values) override;
    [[nodiscard]] bool isKinematic(HaylenHandle world, HaylenHandle ragdoll) override;
    void makeKinematic(HaylenHandle world, HaylenHandle ragdoll) override;
    void makeDynamic(HaylenHandle world, HaylenHandle ragdoll) override;
    [[nodiscard]] float getMotorStrength(HaylenHandle world, HaylenHandle ragdoll) override;
    void setMotorStrength(HaylenHandle world, HaylenHandle ragdoll, float strength) override;
    void joinAnimator(HaylenHandle world, HaylenHandle ragdoll, std::uint64_t tree, std::uint64_t node, std::string_view name, float weight) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world, HaylenHandle ragdoll) override;
    [[nodiscard]] Ragdolls3DClient::RagdollOfWorld fromInstance(HaylenInstance instance) override;

  private:
    // Returns a ragdoll that lives. Throws as `Worlds3DService::require` does, and `core::ContractError` with `HAYLEN_RESULT_STALE` for a ragdoll that is gone.
    [[nodiscard]] Ragdoll3D& require(HaylenHandle world, HaylenHandle ragdoll) const;

    // The body of the root part, which names the ragdoll.
    [[nodiscard]] static HaylenHandle getRoot(const Ragdoll3D& ragdoll);

    // Whether the ragdoll and the body that names it live, which a call on the body may destroy alone.
    [[nodiscard]] static bool isWhole(const Ragdoll3D& ragdoll);

    // Returns the floats of a pose of the skeleton. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a view of another size.
    [[nodiscard]] static std::span<float> getFloats(varn_dataview* values, const animation3d::Skeleton3D& skeleton);

    // Returns a pose of the skeleton of the ragdoll with the values, which the next call writes again. Throws as `getFloats` and `animation3d::Pose3D::writeTransforms` do.
    [[nodiscard]] animation3d::Pose3D& readValues(const Ragdoll3D& ragdoll, varn_dataview* values);

    Worlds3DService& worlds;
    Bodies3DService& bodies;
    Shapes3DService& shapes;
    core::Engine* engine = nullptr;
    physics::OwnedHelpers owned;
    std::optional<animation3d::Pose3D> pose;

    // The one part of the default options, which a caller reads until the next call.
    HaylenPhysics3DRagdolls3DPart defaultPart{};
};

} // namespace haylen::physics3d
