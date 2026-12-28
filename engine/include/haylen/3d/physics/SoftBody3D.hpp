#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionFilter3D.hpp"
#include "haylen/3d/physics/SoftBodyShape3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;

// Handle to a soft body of a 3D world, a cloth, a rope or a soft volume whose vertices the world moves in every step, in meters, kilograms and seconds. Its vertices collide with the rigid bodies of the world and push them, while the queries of the world, sensors and virtual characters find rigid bodies alone. Handles stay cheap to copy, report `false` from `isValid` once the soft body or its world is destroyed, and throw `std::logic_error` when used after that. Every vertex goes by its index in the template.
class SoftBody3D final {
  public:
    // The template places the soft body at the position and rotation. The solver runs `iterations` passes over the constraints in each collision step of the world, so more passes hold a cloth stiffer. The pressure fills a closed surface, in pascals times cubic meters, the linear damping slows every vertex by that share of its speed each second, and the vertex radius keeps the vertices that far from what they collide with. A double-sided soft body collides with both sides of its faces.
    struct Options {
        std::shared_ptr<const SoftBodyShape3D> shape{};
        math::Vec3 position{};
        math::Quat rotation = math::Quat::identity();
        int iterations = 5;
        float pressure = 0.0F;
        float linearDamping = 0.1F;
        float maxLinearSpeed = 500.0F;
        float gravityScale = 1.0F;
        float friction = Body3D::kDefaultFriction;
        float restitution = 0.0F;
        float vertexRadius = 0.0F;
        bool sleepEnabled = true;
        bool doubleSided = false;
        CollisionFilter3D filter{};

        // Throws `std::invalid_argument` with a sentence that names the option for a missing template or one of another backend than `backend`, a rotation that is not of length one, values that are not finite, iterations outside 1 to `kMaxIterations` and values below zero.
        void validate(std::string_view backend) const;
    };

    // The numbers of a soft body that `Simulation3D` reads and writes. The volume of a closed surface only reads.
    enum class Value : std::uint8_t {
        Pressure,
        LinearDamping,
        MaxLinearSpeed,
        GravityScale,
        Friction,
        Restitution,
        VertexRadius,
        Volume,
    };

    // The vectors of each vertex that `readVertices` copies, three floats for each vertex in the world, where a normal is the average of the faces around the vertex by their areas.
    enum class VertexData : std::uint8_t {
        Position,
        Velocity,
        Normal,
    };

    static constexpr int kMaxIterations = 255;

    SoftBody3D() = default;
    // A handle names its world by the key of its slot and generation and its soft body by the id of the simulation.
    SoftBody3D(PhysicsWorld3D* owner, std::uint64_t worldKey, std::uint64_t softBodyId) noexcept : world(owner), key(worldKey), id(softBodyId) {}

    static void describe(core::TypeBuilder<SoftBody3D>& type);

    [[nodiscard]] bool isValid() const noexcept;

    // Takes the soft body out of its world. Destroying a destroyed soft body does nothing.
    void destroy();

    [[nodiscard]] std::shared_ptr<const SoftBodyShape3D> getShape() const;
    [[nodiscard]] std::size_t getVertexCount() const;

    // The box that holds every vertex in the world.
    [[nodiscard]] math::Box3D getBounds() const;

    // A soft body sleeps once its vertices rest, like a rigid body, and anything that moves into it wakes it.
    [[nodiscard]] bool isAwake() const;
    void setAwake(bool value);

    [[nodiscard]] int getIterations() const;
    void setIterations(int value);

    // Each setter throws `std::invalid_argument` for a value that is not finite or below zero.
    [[nodiscard]] float getPressure() const;
    void setPressure(float value);
    [[nodiscard]] float getLinearDamping() const;
    void setLinearDamping(float value);
    [[nodiscard]] float getMaxLinearSpeed() const;
    void setMaxLinearSpeed(float value);
    [[nodiscard]] float getGravityScale() const;
    void setGravityScale(float value);
    [[nodiscard]] float getFriction() const;
    void setFriction(float value);
    [[nodiscard]] float getRestitution() const;
    void setRestitution(float value);
    [[nodiscard]] float getVertexRadius() const;
    void setVertexRadius(float value);

    // The volume that a closed surface holds, in cubic meters.
    [[nodiscard]] float getVolume() const;

    [[nodiscard]] CollisionFilter3D getFilter() const;
    void setFilter(const CollisionFilter3D& value);

    // Copies the positions, velocities or normals of every vertex into `values`, three floats for each vertex in order, which updates the mesh that draws the soft body in one call. Throws `std::invalid_argument` when the values hold fewer than three floats for each vertex.
    void readVertices(VertexData which, std::span<float> values) const;

    // Gives every vertex that is not pinned the velocity that the values hold, three floats for each vertex in order, which wakes the soft body. Throws `std::invalid_argument` as `readVertices` does and for a value that is not finite.
    void writeVelocities(std::span<const float> values);

    // A pinned vertex keeps its place against every force until the app moves it, and a vertex that stops being pinned takes its share of the mass again. Throws `std::out_of_range` for a vertex past the last one.
    [[nodiscard]] bool isPinned(std::uint32_t vertex) const;
    void setPinned(std::uint32_t vertex, bool value);

    // Moves each pinned vertex to its target, three floats for each vertex in the order of `vertices`, over the seconds, so it pulls the vertices around it as it goes, and keeps it at that velocity until it moves again, as a kinematic body does. Throws `std::out_of_range` for a vertex past the last one, `std::invalid_argument` for a vertex that is not pinned, targets that do not hold three floats for each vertex or are not finite and a time that is not positive.
    void moveVertices(std::span<const std::uint32_t> vertices, std::span<const float> targets, float seconds);

    // Pins the vertex to the body where the vertex stands in the body now, so the vertex follows the body in every step, such as a flag on a moving pole or a rope tied to a crate. The body drags the soft body and feels none of its pull. Attaching an attached vertex moves it to the new body, and the attachment ends with the body. Throws `std::out_of_range` for a vertex past the last one, and `std::invalid_argument` for a body that is not a live body of this world.
    void attach(std::uint32_t vertex, const Body3D& body);

    // Ends the attachment of the vertex, which stays pinned where it is. Detaching a vertex without an attachment does nothing.
    void detach(std::uint32_t vertex);

    // Drags each face of an awake soft body toward the velocity of the air for the next step of the time, by the part of its area that faces the air, so a sail catches the wind and a face edge-on to it catches none: by the share `drag` of the difference each second as an acceleration, or as a force of `drag` newtons for each square meter and each meter per second of the difference. A wind field calls it before every step for the soft bodies inside it. Throws `std::invalid_argument` for an air that is not finite, a drag that is not finite or below zero, and a time below zero.
    void applyWind(math::Vec3 air, float drag, bool acceleration, float deltaSeconds);

    // Moves the skinned vertices of the template to where the joints carry them, from the matrices of the joints in the world, one for each inverse bind, so cloth follows the character it is skinned to and simulates within the distance each vertex allows. A hard skin places every skinned vertex at its skinned place, which a soft body needs once when it starts or after a teleport. Throws `std::invalid_argument` for a count of matrices other than the joints of the template and for matrices that are not finite.
    void skin(std::span<const math::Mat4> joints, bool hard = false);

    [[nodiscard]] std::uint64_t getId() const noexcept {
        return id;
    }
    [[nodiscard]] std::uint64_t getWorldKey() const noexcept {
        return key;
    }
    [[nodiscard]] PhysicsWorld3D* getWorld() const noexcept {
        return world;
    }
    [[nodiscard]] friend bool operator==(const SoftBody3D& lhs, const SoftBody3D& rhs) noexcept {
        return lhs.key == rhs.key && lhs.id == rhs.id;
    }

  private:
    // Returns the world of a live soft body. Throws `std::logic_error` once the world or the soft body is destroyed.
    [[nodiscard]] PhysicsWorld3D& checkedWorld() const;

    [[nodiscard]] float getValue(Value which) const;
    void setValue(Value which, std::string_view name, float value);
    void requireVertex(std::uint32_t vertex) const;
    void requireValues(std::size_t count) const;

    PhysicsWorld3D* world = nullptr;
    std::uint64_t key = 0;
    std::uint64_t id = 0;
};

} // namespace haylen::physics3d
