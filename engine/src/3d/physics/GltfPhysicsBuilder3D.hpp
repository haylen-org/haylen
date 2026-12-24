#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "3d/physics/GltfGeometry3D.hpp"
#include "3d/physics/GltfPhysicsParser3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionFilter3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/GltfPhysics3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;

// Makes the bodies and joints of the physics of a glTF file in a world, for `GltfPhysics3D`, which keeps what it made. It places the nodes of the scene in the world, gathers the colliders of each moving node, turns the shapes, materials and filters of the file into those of the world and the joints of the file into joints of six degrees of freedom. It throws `std::invalid_argument` with a sentence that names the file and the node for what the world cannot hold, and leaves what it made in the lists it fills, which its caller takes out again.
class GltfPhysicsBuilder3D final {
  public:
    GltfPhysicsBuilder3D(PhysicsWorld3D& owner, const gltf::GltfDocument3D& source, const GltfPhysics3D::Options& settings);

    void build(std::vector<GltfPhysics3D::NodeBody>& bodies, std::vector<GltfPhysics3D::NodeJoint>& joints, std::vector<GltfPhysics3D::Follower>& followers);

  private:
    using Parser = GltfPhysicsParser3D;

    // Where a node of the scene stands in the world, the scale it gives its shapes, which holds a mirror as a minus on x alone, and the node with a motion that it moves with, itself or a parent.
    struct Placement {
        bool inScene = false;
        Body3D::Transform transform{};
        math::Vec3 scale{1.0F, 1.0F, 1.0F};
        std::optional<std::size_t> mover{};
    };

    void place(std::size_t node, const GltfGeometry3D::Placement& parent, std::optional<std::size_t> mover);
    [[nodiscard]] std::vector<std::size_t> getRoots() const;

    void addMovingBody(std::size_t node, std::vector<GltfPhysics3D::NodeBody>& bodies);
    void addStaticBody(std::size_t node, std::vector<GltfPhysics3D::NodeBody>& bodies);
    void addTrigger(std::size_t node, std::vector<GltfPhysics3D::NodeBody>& bodies, std::vector<GltfPhysics3D::Follower>& followers);
    void addJoint(std::size_t node, const std::vector<GltfPhysics3D::NodeBody>& bodies, std::vector<GltfPhysics3D::NodeJoint>& joints);

    // The shape of a geometry at a node, in the space of the node, sized by the scale of the node.
    [[nodiscard]] std::shared_ptr<const CollisionShape3D> makeShape(const Parser::Geometry& geometry, std::size_t node, bool moving, float density) const;
    [[nodiscard]] CollisionShape3D::Geometry makeImplicit(const Parser::ImplicitShape& shape, math::Vec3 mirroredScale, std::size_t node) const;
    [[nodiscard]] CollisionShape3D::Geometry makePlane(const Parser::ImplicitShape& shape, math::Vec3 scale, bool upsideDown) const;

    // The shape of parts at nodes in the space of the node of their body: the shape of one part at the node itself, or a compound of the parts.
    [[nodiscard]] std::shared_ptr<const CollisionShape3D> joinParts(std::size_t owner, const std::vector<std::size_t>& parts, const std::vector<std::shared_ptr<const CollisionShape3D>>& shapes) const;

    // The one material and the one filter of the colliders of a body, which a body holds for all of its shapes.
    [[nodiscard]] std::optional<std::size_t> agree(std::size_t owner, const std::vector<std::optional<std::size_t>>& values, std::string_view what) const;
    void applyMaterial(Body3D::Options& options, std::optional<std::size_t> material) const;
    [[nodiscard]] CollisionFilter3D makeFilter(std::optional<std::size_t> filter) const;
    [[nodiscard]] std::uint32_t getBits(const std::vector<std::string>& systems, std::size_t filter) const;

    [[nodiscard]] Joint3D::Options describeJoint(std::size_t node, const Parser::JointKind& kind, bool reversed) const;
    void applyLimit(Joint3D::Options& options, const Parser::Limit& limit, std::size_t node, bool reversed) const;
    [[nodiscard]] static Parser::Limit turnOver(const Parser::Limit& limit);
    [[nodiscard]] float getSense(std::size_t node, int axis, bool angular) const;
    static void applyDrive(Joint3D::Options& options, const Parser::Drive& drive, bool reversed);

    [[nodiscard]] static Body3D::Transform relative(const Body3D::Transform& base, const Body3D::Transform& part);
    [[nodiscard]] static std::optional<Body3D> findBody(const std::vector<GltfPhysics3D::NodeBody>& bodies, std::size_t node);
    [[noreturn]] void refuse(std::size_t node, std::string_view predicate) const;

    PhysicsWorld3D& world;
    const gltf::GltfDocument3D& document;
    const GltfPhysics3D::Options& options;
    Parser::Description description;
    std::vector<Placement> placements;
};

} // namespace haylen::physics3d
