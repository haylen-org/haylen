// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `872a7800dc076499b696f9df70fdb3ec4738dc183f54e8fe00d42ab98e7f7bcc`.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/3d/physics/PhysicsCapabilities3D.hpp"
#include "haylen/3d/physics/Shape3DClient.hpp"
#include "haylen/3d/physics/ShapeChild3D.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/3d/physics/SoftBodyShape3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractCapabilities.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The client of the interface `haylen.physics3d.Backend3D`, which calls the table of its provider. A physics engine that simulates 3D worlds by name, such as the built-in `jolt`, and makes the shapes and the templates of soft bodies that the worlds of its own share.
class Backend3DClient final {
  public:
    // The geometry of a shape.
    enum class ShapeKind : std::uint32_t {
        Sphere,
        Box,
        Capsule,
        TaperedCapsule,
        Cylinder,
        TaperedCylinder,
        ConvexHull,
        Mesh,
        HeightField,
        Plane,
        StaticCompound,
        MutableCompound,
        Scaled,
        OffsetCenterOfMass,
    };

    // How the faces of a template resist bending.
    enum class Bend : std::uint32_t {
        None,
        Distance,
        Dihedral,
    };

    // How the vertices of a template stay near the pinned ones.
    enum class Tether : std::uint32_t {
        None,
        Straight,
        Geodesic,
    };

    // A shape that the engine checked, which takes the fields that its kind names.
    struct ShapeSettings {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_SETTINGS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Backend3D.ShapeSettings";

        Backend3DClient::ShapeKind kind{};
        float density{};
        float radius{};
        haylen::math::Vec3 size{};
        float height{};
        float topRadius{};
        float bottomRadius{};
        bool hasConvexRadius{};
        float convexRadius{};
        std::span<const HaylenVec3> points{};
        std::span<const float> positions{};
        std::span<const uint32_t> indices{};
        std::span<const float> heights{};
        std::int32_t sampleCount{};
        haylen::math::Vec3 scale{};
        haylen::math::Vec3 offset{};
        std::span<const uint32_t> holes{};
        haylen::math::Vec3 normal{};
        float distance{};
        float halfExtent{};
        std::span<const HaylenPhysics3DShapeChild3D> children{};
        Shape3DClient shape{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DBackend3DShapeSettings toC(const ShapeSettings& value) noexcept {
            HaylenPhysics3DBackend3DShapeSettings result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.density = value.density;
            result.radius = value.radius;
            result.size = haylen::core::ContractValues::toC(value.size);
            result.height = value.height;
            result.topRadius = value.topRadius;
            result.bottomRadius = value.bottomRadius;
            result.hasConvexRadius = value.hasConvexRadius;
            result.convexRadius = value.convexRadius;
            result.points = value.points.data();
            result.pointsCount = value.points.size();
            result.positions = value.positions.data();
            result.positionsCount = value.positions.size();
            result.indices = value.indices.data();
            result.indicesCount = value.indices.size();
            result.heights = value.heights.data();
            result.heightsCount = value.heights.size();
            result.sampleCount = value.sampleCount;
            result.scale = haylen::core::ContractValues::toC(value.scale);
            result.offset = haylen::core::ContractValues::toC(value.offset);
            result.holes = value.holes.data();
            result.holesCount = value.holes.size();
            result.normal = haylen::core::ContractValues::toC(value.normal);
            result.distance = value.distance;
            result.halfExtent = value.halfExtent;
            result.children = value.children.data();
            result.childrenCount = value.children.size();
            result.shape = value.shape.getObject();
            return result;
        }
        [[nodiscard]] static ShapeSettings fromC(const HaylenPhysics3DBackend3DShapeSettings& value) noexcept {
            ShapeSettings result;
            result.kind = static_cast<Backend3DClient::ShapeKind>(value.kind);
            result.density = value.density;
            result.radius = value.radius;
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.height = value.height;
            result.topRadius = value.topRadius;
            result.bottomRadius = value.bottomRadius;
            result.hasConvexRadius = value.hasConvexRadius;
            result.convexRadius = value.convexRadius;
            result.points = value.pointsCount == 0 ? std::span<const HaylenVec3>() : std::span<const HaylenVec3>(value.points, value.pointsCount);
            result.positions = value.positionsCount == 0 ? std::span<const float>() : std::span<const float>(value.positions, value.positionsCount);
            result.indices = value.indicesCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.indices, value.indicesCount);
            result.heights = value.heightsCount == 0 ? std::span<const float>() : std::span<const float>(value.heights, value.heightsCount);
            result.sampleCount = value.sampleCount;
            result.scale = haylen::core::ContractValues::fromC(value.scale);
            result.offset = haylen::core::ContractValues::fromC(value.offset);
            result.holes = value.holesCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.holes, value.holesCount);
            result.normal = haylen::core::ContractValues::fromC(value.normal);
            result.distance = value.distance;
            result.halfExtent = value.halfExtent;
            result.children = value.childrenCount == 0 ? std::span<const HaylenPhysics3DShapeChild3D>() : std::span<const HaylenPhysics3DShapeChild3D>(value.children, value.childrenCount);
            result.shape = Shape3DClient(value.shape);
            result.next = value.header.next;
            return result;
        }
    };

    // An edge of a template.
    struct Edge {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_BACKEND3D_EDGE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Backend3D.Edge";

        std::uint32_t first{};
        std::uint32_t second{};
        bool bend{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DBackend3DEdge toC(const Edge& value) noexcept {
            HaylenPhysics3DBackend3DEdge result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.first = value.first;
            result.second = value.second;
            result.bend = value.bend;
            return result;
        }
        [[nodiscard]] static Edge fromC(const HaylenPhysics3DBackend3DEdge& value) noexcept {
            Edge result;
            result.first = value.first;
            result.second = value.second;
            result.bend = value.bend;
            result.next = value.header.next;
            return result;
        }
    };

    // The weight of a joint on a skinned vertex.
    struct SkinWeight {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_BACKEND3D_SKIN_WEIGHT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Backend3D.SkinWeight";

        std::uint32_t joint{};
        float weight{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DBackend3DSkinWeight toC(const SkinWeight& value) noexcept {
            HaylenPhysics3DBackend3DSkinWeight result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.joint = value.joint;
            result.weight = value.weight;
            return result;
        }
        [[nodiscard]] static SkinWeight fromC(const HaylenPhysics3DBackend3DSkinWeight& value) noexcept {
            SkinWeight result;
            result.joint = value.joint;
            result.weight = value.weight;
            result.next = value.header.next;
            return result;
        }
    };

    // A vertex that the joints of a skeleton hold near their pose.
    struct SkinnedVertex {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_BACKEND3D_SKINNED_VERTEX_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Backend3D.SkinnedVertex";

        std::uint32_t vertex{};
        std::span<const HaylenPhysics3DBackend3DSkinWeight> weights{};
        float maxDistance{};
        bool hasBackStopDistance{};
        float backStopDistance{};
        float backStopRadius{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DBackend3DSkinnedVertex toC(const SkinnedVertex& value) noexcept {
            HaylenPhysics3DBackend3DSkinnedVertex result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.vertex = value.vertex;
            result.weights = value.weights.data();
            result.weightsCount = value.weights.size();
            result.maxDistance = value.maxDistance;
            result.hasBackStopDistance = value.hasBackStopDistance;
            result.backStopDistance = value.backStopDistance;
            result.backStopRadius = value.backStopRadius;
            return result;
        }
        [[nodiscard]] static SkinnedVertex fromC(const HaylenPhysics3DBackend3DSkinnedVertex& value) noexcept {
            SkinnedVertex result;
            result.vertex = value.vertex;
            result.weights = value.weightsCount == 0 ? std::span<const HaylenPhysics3DBackend3DSkinWeight>() : std::span<const HaylenPhysics3DBackend3DSkinWeight>(value.weights, value.weightsCount);
            result.maxDistance = value.maxDistance;
            result.hasBackStopDistance = value.hasBackStopDistance;
            result.backStopDistance = value.backStopDistance;
            result.backStopRadius = value.backStopRadius;
            result.next = value.header.next;
            return result;
        }
    };

    // A template of soft bodies that the engine checked.
    struct SoftBodyShapeSettings {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_BACKEND3D_SOFT_BODY_SHAPE_SETTINGS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Backend3D.SoftBodyShapeSettings";

        std::span<const HaylenVec3> vertices{};
        std::span<const uint32_t> faces{};
        std::span<const HaylenPhysics3DBackend3DEdge> edges{};
        std::span<const uint32_t> tetrahedra{};
        std::span<const uint32_t> pinned{};
        float mass{};
        float stretchCompliance{};
        float shearCompliance{};
        Backend3DClient::Bend bend{};
        float bendCompliance{};
        float volumeCompliance{};
        Backend3DClient::Tether tether{};
        float tetherStretch{};
        std::span<const HaylenMat4> inverseBinds{};
        std::span<const HaylenPhysics3DBackend3DSkinnedVertex> skinned{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DBackend3DSoftBodyShapeSettings toC(const SoftBodyShapeSettings& value) noexcept {
            HaylenPhysics3DBackend3DSoftBodyShapeSettings result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.vertices = value.vertices.data();
            result.verticesCount = value.vertices.size();
            result.faces = value.faces.data();
            result.facesCount = value.faces.size();
            result.edges = value.edges.data();
            result.edgesCount = value.edges.size();
            result.tetrahedra = value.tetrahedra.data();
            result.tetrahedraCount = value.tetrahedra.size();
            result.pinned = value.pinned.data();
            result.pinnedCount = value.pinned.size();
            result.mass = value.mass;
            result.stretchCompliance = value.stretchCompliance;
            result.shearCompliance = value.shearCompliance;
            result.bend = static_cast<std::uint32_t>(value.bend);
            result.bendCompliance = value.bendCompliance;
            result.volumeCompliance = value.volumeCompliance;
            result.tether = static_cast<std::uint32_t>(value.tether);
            result.tetherStretch = value.tetherStretch;
            result.inverseBinds = value.inverseBinds.data();
            result.inverseBindsCount = value.inverseBinds.size();
            result.skinned = value.skinned.data();
            result.skinnedCount = value.skinned.size();
            return result;
        }
        [[nodiscard]] static SoftBodyShapeSettings fromC(const HaylenPhysics3DBackend3DSoftBodyShapeSettings& value) noexcept {
            SoftBodyShapeSettings result;
            result.vertices = value.verticesCount == 0 ? std::span<const HaylenVec3>() : std::span<const HaylenVec3>(value.vertices, value.verticesCount);
            result.faces = value.facesCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.faces, value.facesCount);
            result.edges = value.edgesCount == 0 ? std::span<const HaylenPhysics3DBackend3DEdge>() : std::span<const HaylenPhysics3DBackend3DEdge>(value.edges, value.edgesCount);
            result.tetrahedra = value.tetrahedraCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.tetrahedra, value.tetrahedraCount);
            result.pinned = value.pinnedCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.pinned, value.pinnedCount);
            result.mass = value.mass;
            result.stretchCompliance = value.stretchCompliance;
            result.shearCompliance = value.shearCompliance;
            result.bend = static_cast<Backend3DClient::Bend>(value.bend);
            result.bendCompliance = value.bendCompliance;
            result.volumeCompliance = value.volumeCompliance;
            result.tether = static_cast<Backend3DClient::Tether>(value.tether);
            result.tetherStretch = value.tetherStretch;
            result.inverseBinds = value.inverseBindsCount == 0 ? std::span<const HaylenMat4>() : std::span<const HaylenMat4>(value.inverseBinds, value.inverseBindsCount);
            result.skinned = value.skinnedCount == 0 ? std::span<const HaylenPhysics3DBackend3DSkinnedVertex>() : std::span<const HaylenPhysics3DBackend3DSkinnedVertex>(value.skinned, value.skinnedCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics3d.Backend3D";

    Backend3DClient() = default;
    explicit Backend3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics3DBackend3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getName == nullptr) {
            return "the function \"getName\"";
        }
        if (table->createSimulation == nullptr) {
            return "the function \"createSimulation\"";
        }
        if (table->createShape == nullptr) {
            return "the function \"createShape\"";
        }
        return {};
    }

    // What a backend without a capability lacks, as the end of a sentence about the backend.
    static constexpr std::string_view kWithoutSoftBodies = "simulates no soft bodies";

    // Finds the first function that the table lacks for a capability that the backend names, or gives for one that it does not name.
    [[nodiscard]] std::optional<haylen::core::ContractCapabilities::Mismatch> findMismatch(const PhysicsCapabilities3D& capabilities) const noexcept {
        if (const auto found = haylen::core::ContractCapabilities::find("softBodies", capabilities.softBodies, {{"createSoftBodyShape", table->createSoftBodyShape != nullptr}})) {
            return found;
        }
        return std::nullopt;
    }

    [[nodiscard]] std::string_view getName() const noexcept {
        return haylen::core::ContractValues::fromC(table->getName(self));
    }

    [[nodiscard]] PhysicsCapabilities3D getCapabilities() const noexcept {
        if (table->getCapabilities == nullptr) {
            return {};
        }
        HaylenPhysics3DPhysicsCapabilities3D result{};
        table->getCapabilities(self, &result);
        return PhysicsCapabilities3D::fromC(result);
    }

    [[nodiscard]] Simulation3DClient createSimulation(const Simulation3DClient::Settings& options) const {
        const HaylenPhysics3DSimulation3DSettings optionsValue = Simulation3DClient::Settings::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->createSimulation(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "createSimulation");
        failure.requireWhole<Simulation3DClient>(result, kName, "createSimulation");
        return Simulation3DClient(result);
    }

    [[nodiscard]] Shape3DClient createShape(const Backend3DClient::ShapeSettings& options) const {
        const HaylenPhysics3DBackend3DShapeSettings optionsValue = Backend3DClient::ShapeSettings::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->createShape(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "createShape");
        failure.requireWhole<Shape3DClient>(result, kName, "createShape");
        return Shape3DClient(result);
    }

    [[nodiscard]] SoftBodyShape3DClient createSoftBodyShape(const Backend3DClient::SoftBodyShapeSettings& options) const {
        if (table->createSoftBodyShape == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend simulates no soft bodies.");
        }
        const HaylenPhysics3DBackend3DSoftBodyShapeSettings optionsValue = Backend3DClient::SoftBodyShapeSettings::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->createSoftBodyShape(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "createSoftBodyShape");
        failure.requireWhole<SoftBodyShape3DClient>(result, kName, "createSoftBodyShape");
        return SoftBodyShape3DClient(result);
    }

  private:
    const HaylenPhysics3DBackend3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::Backend3DClient::ShapeKind> : EnumTable<haylen::physics3d::Backend3DClient::ShapeKind> {
    static constexpr std::array<Entry, 14> kNames{{{"sphere", Value::Sphere}, {"box", Value::Box}, {"capsule", Value::Capsule}, {"taperedCapsule", Value::TaperedCapsule}, {"cylinder", Value::Cylinder}, {"taperedCylinder", Value::TaperedCylinder}, {"convexHull", Value::ConvexHull}, {"mesh", Value::Mesh}, {"heightField", Value::HeightField}, {"plane", Value::Plane}, {"staticCompound", Value::StaticCompound}, {"mutableCompound", Value::MutableCompound}, {"scaled", Value::Scaled}, {"offsetCenterOfMass", Value::OffsetCenterOfMass}}};
};

template <> struct EnumNames<haylen::physics3d::Backend3DClient::Bend> : EnumTable<haylen::physics3d::Backend3DClient::Bend> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"distance", Value::Distance}, {"dihedral", Value::Dihedral}}};
};

template <> struct EnumNames<haylen::physics3d::Backend3DClient::Tether> : EnumTable<haylen::physics3d::Backend3DClient::Tether> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"straight", Value::Straight}, {"geodesic", Value::Geodesic}}};
};

} // namespace haylen::core
