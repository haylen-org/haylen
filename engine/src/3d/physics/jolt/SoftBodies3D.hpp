#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Core/StreamIn.h>
#include <Jolt/Core/StreamOut.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/SoftBody/SoftBodyMotionProperties.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "3d/physics/jolt/Layers3D.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"

namespace haylen::physics3d::jolt {

// The soft bodies of a simulation, which are bodies of Jolt in the soft part of the broad phase, so the queries, the events and the contact listeners of the world never meet them. Each keeps its template, its filter and the storage that its wind and its skin reuse, so a step allocates nothing for them once they grew.
class SoftBodies3D final {
  public:
    using SoftBodyId = physics3d::Simulation3D::SoftBodyId;

    SoftBodies3D(JPH::PhysicsSystem& physics, Layers3D& bodyLayers, JPH::TempAllocator& temporary) noexcept : system(physics), layers(bodyLayers), allocator(temporary) {}

    SoftBodies3D(const SoftBodies3D&) = delete;
    SoftBodies3D& operator=(const SoftBodies3D&) = delete;

    [[nodiscard]] std::optional<SoftBodyId> add(const SoftBody3D::Options& options);
    void destroy(SoftBodyId id);
    [[nodiscard]] bool isValid(SoftBodyId id) const noexcept;
    [[nodiscard]] std::size_t getCount() const noexcept {
        return count;
    }

    // The vertices of the soft bodies that are awake, which decide whether a step spreads over the workers.
    [[nodiscard]] std::size_t countActiveVertices() const;

    [[nodiscard]] std::shared_ptr<const physics3d::SoftBodyShape3D> getShape(SoftBodyId id) const;
    [[nodiscard]] math::Box3D getBounds(SoftBodyId id) const;
    [[nodiscard]] bool isAwake(SoftBodyId id) const;
    void setAwake(SoftBodyId id, bool value);
    [[nodiscard]] int getIterations(SoftBodyId id) const;
    void setIterations(SoftBodyId id, int value);
    [[nodiscard]] float getValue(SoftBodyId id, SoftBody3D::Value which) const;
    void setValue(SoftBodyId id, SoftBody3D::Value which, float value);
    [[nodiscard]] CollisionFilter3D getFilter(SoftBodyId id) const;
    void setFilter(SoftBodyId id, const CollisionFilter3D& value);
    void readVertices(SoftBodyId id, SoftBody3D::VertexData which, std::span<float> values) const;
    void writeVelocities(SoftBodyId id, std::span<const float> values);
    [[nodiscard]] bool isPinned(SoftBodyId id, std::uint32_t vertex) const;
    void setPinned(SoftBodyId id, std::uint32_t vertex, bool value);
    void moveVertex(SoftBodyId id, std::uint32_t vertex, math::Vec3 target, float seconds);
    void blow(SoftBodyId id, math::Vec3 air, float drag, bool acceleration, float deltaSeconds);
    void skin(SoftBodyId id, std::span<const math::Mat4> joints, bool hard);
    void collect(const math::Box3D& box, std::uint32_t mask, std::vector<SoftBodyId>& ids) const;

    // Writes the settings of a soft body, its pinned vertices among them, which Jolt leaves out of its states, and takes them back.
    void saveSettings(SoftBodyId id, JPH::StreamOut& stream) const;
    void restoreSettings(SoftBodyId id, JPH::StreamIn& stream);

    // Mixes what the state of a soft body needs to match.
    void hashLayout(SoftBodyId id, JPH::StreamOut& hash) const;

  private:
    // A pinned vertex this near its target, in meters, stands at it.
    static constexpr float kStill = 1.0e-4F;

    // What a soft body keeps beside its body of Jolt. The pushes and areas of the vertices hold the wind of a step, and the joints hold the matrices of its skin.
    struct Record {
        SoftBodyId id = 0;
        std::shared_ptr<const physics3d::SoftBodyShape3D> shape;
        CollisionFilter3D filter;
        JPH::Array<JPH::Vec3> pushes;
        std::vector<float> areas;
        JPH::Array<JPH::Mat44> joints;
        bool skinned = false;
    };

    // The settings of a soft body that its setters change, with the mass that its pinned vertices leave it.
    struct Settings {
        CollisionFilter3D filter{};
        JPH::uint32 iterations = 0;
        float pressure = 0.0F;
        float linearDamping = 0.0F;
        float maxLinearVelocity = 0.0F;
        float gravityFactor = 0.0F;
        float vertexRadius = 0.0F;
        float friction = 0.0F;
        float restitution = 0.0F;
        bool skinned = false;
        bool skinConstraints = false;
        float inverseMass = 0.0F;
        JPH::Vec3 inverseInertia = JPH::Vec3::sZero();
        JPH::Quat inertiaRotation = JPH::Quat::sIdentity();
    };

    [[nodiscard]] JPH::Body& getBody(SoftBodyId id) const;
    [[nodiscard]] JPH::SoftBodyMotionProperties& getMotion(SoftBodyId id) const;
    [[nodiscard]] Record& getRecord(SoftBodyId id);
    [[nodiscard]] const Record& getRecord(SoftBodyId id) const;
    void wake(SoftBodyId id);

    // Writes the normal of each vertex in the world, the average of the faces around it by their areas.
    void readNormals(SoftBodyId id, std::span<float> values) const;

    JPH::PhysicsSystem& system;
    Layers3D& layers;
    JPH::TempAllocator& allocator;
    std::vector<Record> records;
    std::size_t count = 0;
};

} // namespace haylen::physics3d::jolt
