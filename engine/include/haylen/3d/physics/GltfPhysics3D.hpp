#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/core/Connection.hpp"

namespace haylen::gltf {
struct GltfDocument3D;
}

namespace haylen::physics3d {

class CollisionCategories3D;
class PhysicsWorld3D;

// The rigid bodies, colliders, triggers and joints that a glTF file describes with the extension `KHR_physics_rigid_bodies` and the shapes of `KHR_implicit_shapes`, added to a 3D world where the nodes of a scene of the file stand. A node with a motion is a dynamic or kinematic body made of the colliders of the node and of its children that move with it, a collider outside every moving node is a static body, a trigger is a sensor body, which follows the body it belongs to after every step and never reports it, and a joint holds the bodies of its two nodes. The physics owns what it made and takes it out of the world when it is destroyed, so it must go before its world.
class GltfPhysics3D final {
  public:
    // The scene of the file, its default scene or the first one by default, stands at the transform in the world. The collision systems of the filters of the file are the names of `categories`, the categories of `physics3d.categories` in `haylen.json`.
    struct Options {
        std::optional<std::size_t> scene{};
        Body3D::Transform transform{};
        const CollisionCategories3D* categories = nullptr;
    };

    // A body made for a node of the file, its index in the file.
    struct NodeBody {
        std::size_t node = 0;
        Body3D body{};
    };

    struct NodeJoint {
        std::size_t node = 0;
        Joint3D joint{};
    };

    // Throws `std::invalid_argument` with a sentence that names the file, the node and the key for physics that the file breaks or that the world cannot hold, as the guide lists, `std::length_error` when the world runs out of bodies, and `std::logic_error` once the world is destroyed. Nothing stays in the world when it throws.
    GltfPhysics3D(PhysicsWorld3D& owner, const gltf::GltfDocument3D& document, const Options& settings);
    ~GltfPhysics3D();

    GltfPhysics3D(const GltfPhysics3D&) = delete;
    GltfPhysics3D& operator=(const GltfPhysics3D&) = delete;

    // Takes every joint and body that the physics made out of the world. Destroying a destroyed physics does nothing.
    void destroy() noexcept;
    [[nodiscard]] bool isValid() const noexcept {
        return valid;
    }

    // The bodies and joints in the order of their nodes.
    [[nodiscard]] const std::vector<NodeBody>& getBodies() const noexcept {
        return bodies;
    }
    [[nodiscard]] const std::vector<NodeJoint>& getJoints() const noexcept {
        return joints;
    }

    // The body or joint made for the node, or nothing. A node with both a motion and a trigger answers its body that moves.
    [[nodiscard]] std::optional<Body3D> findBody(std::size_t node) const;
    [[nodiscard]] std::optional<Joint3D> findJoint(std::size_t node) const;

  private:
    friend class GltfPhysicsBuilder3D;

    // A trigger inside a moving body is a kinematic sensor that takes the transform of that body and its offset after every step.
    struct Follower {
        Body3D sensor{};
        Body3D body{};
        Body3D::Transform offset{};
    };

    void follow();

    PhysicsWorld3D& world;
    std::vector<NodeBody> bodies;
    std::vector<NodeJoint> joints;
    std::vector<Follower> followers;
    core::Connection hook;
    bool valid = false;
};

} // namespace haylen::physics3d
