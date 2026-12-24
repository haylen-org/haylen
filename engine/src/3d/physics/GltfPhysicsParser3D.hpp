#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// Reads the physics that a glTF file describes, the extension `KHR_physics_rigid_bodies` of its nodes and of the document and the shapes of `KHR_implicit_shapes`, into plain values, with every index checked against the lists it points into. Throws `std::invalid_argument` with a sentence that names the file, the object and the key for a value of the wrong type or out of its range.
class GltfPhysicsParser3D final {
  public:
    static constexpr std::string_view kRigidBodies = "KHR_physics_rigid_bodies";
    static constexpr std::string_view kImplicitShapes = "KHR_implicit_shapes";

    // A shape of `KHR_implicit_shapes`, centered at the origin of its node: a sphere, a box, a capsule or a cylinder along `y`, whose height runs between the centers of the caps of a capsule and between the faces of a cylinder, or a plane whose normal is `y`, without an end along the sizes that it does not give.
    struct ImplicitShape {
        enum class Kind : std::uint8_t {
            Sphere,
            Box,
            Capsule,
            Cylinder,
            Plane,
        };

        Kind kind = Kind::Sphere;
        float radius = 0.5F;
        math::Vec3 size{1.0F, 1.0F, 1.0F};
        float height = 0.5F;
        float radiusTop = 0.25F;
        float radiusBottom = 0.25F;
        std::optional<float> sizeX{};
        std::optional<float> sizeZ{};
        bool doubleSided = false;
    };

    // What a collider or a trigger is made of: a shape of the document or the mesh of the file, or the hull of either.
    struct Geometry {
        std::optional<std::size_t> shape{};
        std::optional<std::size_t> mesh{};
        bool convexHull = false;
    };

    struct Material {
        float staticFriction = 0.6F;
        float dynamicFriction = 0.6F;
        float restitution = 0.0F;
        std::optional<Body3D::CombineRule> frictionCombine{};
        std::optional<Body3D::CombineRule> restitutionCombine{};
    };

    struct Filter {
        std::vector<std::string> systems{};
        std::optional<std::vector<std::string>> collideWith{};
        std::optional<std::vector<std::string>> notCollideWith{};
    };

    // A limit of a joint along or around one, two or three axes of its frame.
    struct Limit {
        std::vector<int> linearAxes{};
        std::vector<int> angularAxes{};
        std::optional<float> min{};
        std::optional<float> max{};
        std::optional<float> stiffness{};
        float damping = 0.0F;
    };

    // A drive of a joint along or around one axis of its frame, whose spring takes forces, or accelerations in the mode `acceleration`.
    struct Drive {
        enum class Type : std::uint8_t {
            Linear,
            Angular,
        };

        enum class Mode : std::uint8_t {
            Force,
            Acceleration,
        };

        Type type = Type::Linear;
        Mode mode = Mode::Force;
        int axis = 0;
        std::optional<float> maxForce{};
        std::optional<float> positionTarget{};
        std::optional<float> velocityTarget{};
        float stiffness = 0.0F;
        float damping = 0.0F;
    };

    struct JointKind {
        std::vector<Limit> limits{};
        std::vector<Drive> drives{};
    };

    struct Motion {
        bool kinematic = false;
        std::optional<float> mass{};
        std::optional<math::Vec3> centerOfMass{};
        std::optional<math::Vec3> inertiaDiagonal{};
        std::optional<math::Quat> inertiaOrientation{};
        math::Vec3 linearVelocity{};
        math::Vec3 angularVelocity{};
        float gravityFactor = 1.0F;
    };

    struct Collider {
        Geometry geometry{};
        std::optional<std::size_t> material{};
        std::optional<std::size_t> filter{};
    };

    struct Trigger {
        std::optional<Geometry> geometry{};
        std::vector<std::size_t> nodes{};
        std::optional<std::size_t> filter{};
    };

    struct NodeJoint {
        std::size_t connectedNode = 0;
        std::size_t joint = 0;
        bool enableCollision = false;
    };

    struct NodePhysics {
        std::optional<Motion> motion{};
        std::optional<Collider> collider{};
        std::optional<Trigger> trigger{};
        std::optional<NodeJoint> joint{};
    };

    // The physics of a document, with the physics of each node at the index of the node.
    struct Description {
        std::vector<ImplicitShape> shapes{};
        std::vector<Material> materials{};
        std::vector<Filter> filters{};
        std::vector<JointKind> joints{};
        std::vector<std::optional<NodePhysics>> nodes{};
    };

    explicit GltfPhysicsParser3D(const gltf::GltfDocument3D& source) : document(source) {}

    [[nodiscard]] Description parse() const;

  private:
    // Reads the list of shapes that `KHR_implicit_shapes` keeps, which the core of glTF 2.1 holds as its `shapes`.
    [[nodiscard]] std::vector<ImplicitShape> readShapes(const core::Json& list) const;
    [[nodiscard]] ImplicitShape readShape(const core::Json& value, std::size_t index) const;
    [[nodiscard]] Material readMaterial(const core::Json& value, const std::string& owner) const;
    [[nodiscard]] Filter readFilter(const core::Json& value, const std::string& owner) const;
    [[nodiscard]] JointKind readJoint(const core::Json& value, const std::string& owner) const;
    [[nodiscard]] Limit readLimit(const core::Json& value, const std::string& owner) const;
    [[nodiscard]] Drive readDrive(const core::Json& value, const std::string& owner) const;
    [[nodiscard]] NodePhysics readNode(const core::Json& value, const Description& description, std::size_t node) const;
    [[nodiscard]] Motion readMotion(const core::Json& value, const std::string& owner) const;
    [[nodiscard]] Geometry readGeometry(const core::Json& value, const Description& description, const std::string& owner) const;

    // The members of an object of the file, which raise the sentence of a value of the wrong type.
    [[nodiscard]] const core::Json& requireObject(const core::Json& value, const std::string& owner) const;
    [[nodiscard]] const core::Json* find(const core::Json& object, std::string_view key) const;
    [[nodiscard]] const core::Json* findList(const core::Json& object, std::string_view key, const std::string& owner) const;
    [[nodiscard]] float readPositive(const core::Json& object, std::string_view key, const std::string& owner, float fallback) const;
    [[nodiscard]] float readNonNegative(const core::Json& object, std::string_view key, const std::string& owner, float fallback) const;
    [[nodiscard]] float readNumber(const core::Json& object, std::string_view key, const std::string& owner, float fallback) const;
    [[nodiscard]] std::optional<float> readOptionalNumber(const core::Json& object, std::string_view key, const std::string& owner) const;
    [[nodiscard]] bool readBoolean(const core::Json& object, std::string_view key, const std::string& owner, bool fallback) const;
    [[nodiscard]] std::optional<std::size_t> readIndex(const core::Json& object, std::string_view key, const std::string& owner, std::size_t count) const;
    [[nodiscard]] std::optional<math::Vec3> readVec3(const core::Json& object, std::string_view key, const std::string& owner) const;
    [[nodiscard]] std::optional<std::vector<std::string>> readNames(const core::Json& object, std::string_view key, const std::string& owner) const;
    [[nodiscard]] std::vector<int> readAxes(const core::Json& object, std::string_view key, const std::string& owner) const;
    [[nodiscard]] std::optional<Body3D::CombineRule> readCombine(const core::Json& object, std::string_view key, const std::string& owner) const;
    [[noreturn]] void wrong(std::string_view key, const std::string& owner, std::string_view expected) const;

    const gltf::GltfDocument3D& document;
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::GltfPhysicsParser3D::Drive::Type> : EnumTable<haylen::physics3d::GltfPhysicsParser3D::Drive::Type> {
    static constexpr std::array<Entry, 2> kNames{{{"linear", Value::Linear}, {"angular", Value::Angular}}};
};

template <> struct EnumNames<haylen::physics3d::GltfPhysicsParser3D::Drive::Mode> : EnumTable<haylen::physics3d::GltfPhysicsParser3D::Drive::Mode> {
    static constexpr std::array<Entry, 2> kNames{{{"force", Value::Force}, {"acceleration", Value::Acceleration}}};
};

template <> struct EnumNames<haylen::physics3d::GltfPhysicsParser3D::ImplicitShape::Kind> : EnumTable<haylen::physics3d::GltfPhysicsParser3D::ImplicitShape::Kind> {
    static constexpr std::array<Entry, 5> kNames{{{"sphere", Value::Sphere}, {"box", Value::Box}, {"capsule", Value::Capsule}, {"cylinder", Value::Cylinder}, {"plane", Value::Plane}}};
};

} // namespace haylen::core
