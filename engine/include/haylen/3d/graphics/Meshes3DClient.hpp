// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `fdbc2f40130bbc4d4bd4d164805394f4e6420786a69bfd39d2e7a97b71e5480c`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/IndexType.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::graphics3d {

// The client of the service `haylen.graphics3d.Meshes3D`, which calls the table of its provider. The meshes of plugins, made of vertices and indices in memory, which the instances of `RenderWorlds3D` and the nodes of scripts draw. Each one lives until it is released or its owner ends, and as long as something that draws still holds it. When another GPU device replaces a lost one, a mesh comes back with its content, unless `discardContent` let go of it.
class Meshes3DClient final {
  public:
    // What a list of values tells of each vertex.
    enum class Semantic : std::uint32_t {
        Position,
        Normal,
        Tangent,
        Uv0,
        Uv1,
        Color,
        Joints,
        Weights,
        Barycentric,
    };

    // How the numbers of a value lie in memory.
    enum class Format : std::uint32_t {
        Full,
        Half,
        Short,
        Byte,
        Packed,
        Octahedral,
    };

    // How the GPU keeps the vertices.
    enum class Layout : std::uint32_t {
        Interleaved,
        SeparatePositions,
    };

    // How a merge ended.
    enum class Outcome : std::uint32_t {
        Completed,
        Failed,
    };

    // The values of one kind for every vertex.
    struct Attribute {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_MESHES3D_ATTRIBUTE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.Meshes3D.Attribute";

        Meshes3DClient::Semantic semantic{};
        Meshes3DClient::Format format{};
        std::span<const std::byte> values{};
        std::uint32_t offset{};
        std::uint32_t stride{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DMeshes3DAttribute toC(const Attribute& value) noexcept {
            HaylenGraphics3DMeshes3DAttribute result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.semantic = static_cast<std::uint32_t>(value.semantic);
            result.format = static_cast<std::uint32_t>(value.format);
            result.values = haylen::core::ContractValues::toC(value.values);
            result.offset = value.offset;
            result.stride = value.stride;
            return result;
        }
        [[nodiscard]] static Attribute fromC(const HaylenGraphics3DMeshes3DAttribute& value) noexcept {
            Attribute result;
            result.semantic = static_cast<Meshes3DClient::Semantic>(value.semantic);
            result.format = static_cast<Meshes3DClient::Format>(value.format);
            result.values = haylen::core::ContractValues::fromC(value.values);
            result.offset = value.offset;
            result.stride = value.stride;
            result.next = value.header.next;
            return result;
        }
    };

    // A range of triangles that draws with one material.
    struct Submesh {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_MESHES3D_SUBMESH_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.Meshes3D.Submesh";

        std::uint32_t level{};
        std::uint32_t firstIndex{};
        std::uint32_t indexCount{};
        std::uint32_t material{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DMeshes3DSubmesh toC(const Submesh& value) noexcept {
            HaylenGraphics3DMeshes3DSubmesh result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.level = value.level;
            result.firstIndex = value.firstIndex;
            result.indexCount = value.indexCount;
            result.material = value.material;
            return result;
        }
        [[nodiscard]] static Submesh fromC(const HaylenGraphics3DMeshes3DSubmesh& value) noexcept {
            Submesh result;
            result.level = value.level;
            result.firstIndex = value.firstIndex;
            result.indexCount = value.indexCount;
            result.material = value.material;
            result.next = value.header.next;
            return result;
        }
    };

    // A shape that the mesh blends toward by a weight, as offsets of its vertices, three numbers for each vertex.
    struct MorphTarget {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_MESHES3D_MORPH_TARGET_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.Meshes3D.MorphTarget";

        std::string_view name{};
        std::span<const float> positions{};
        std::span<const float> normals{};
        std::span<const float> tangents{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DMeshes3DMorphTarget toC(const MorphTarget& value) noexcept {
            HaylenGraphics3DMeshes3DMorphTarget result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.positions = value.positions.data();
            result.positionsCount = value.positions.size();
            result.normals = value.normals.data();
            result.normalsCount = value.normals.size();
            result.tangents = value.tangents.data();
            result.tangentsCount = value.tangents.size();
            return result;
        }
        [[nodiscard]] static MorphTarget fromC(const HaylenGraphics3DMeshes3DMorphTarget& value) noexcept {
            MorphTarget result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.positions = value.positionsCount == 0 ? std::span<const float>() : std::span<const float>(value.positions, value.positionsCount);
            result.normals = value.normalsCount == 0 ? std::span<const float>() : std::span<const float>(value.normals, value.normalsCount);
            result.tangents = value.tangentsCount == 0 ? std::span<const float>() : std::span<const float>(value.tangents, value.tangentsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // What a mesh is made of and how it changes. A struct with vertices alone makes a mesh of triangles with one material that stays as it is.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_MESHES3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.Meshes3D.Options";

        std::uint32_t vertexCount{};
        std::span<const HaylenGraphics3DMeshes3DAttribute> attributes{};
        haylen::gpu::IndexType indexType{};
        std::span<const std::byte> indices{};
        std::span<const HaylenGraphics3DMeshes3DSubmesh> submeshes{};
        std::span<const float> screenSizes{};
        std::span<const float> levelErrors{};
        std::span<const HaylenGraphics3DMeshes3DMorphTarget> morphTargets{};
        bool generateNormals{};
        float smoothingAngle{};
        bool generateTangents{};
        bool dynamic{};
        bool pickable{};
        bool keepData{};
        bool motion{};
        bool shadowVolume{};
        Meshes3DClient::Layout layout{};
        bool setsBounds{};
        haylen::math::Box3D bounds{};
        bool discardContent{};
        std::string_view label{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DMeshes3DOptions toC(const Options& value) noexcept {
            HaylenGraphics3DMeshes3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.vertexCount = value.vertexCount;
            result.attributes = value.attributes.data();
            result.attributesCount = value.attributes.size();
            result.indexType = static_cast<std::uint32_t>(value.indexType);
            result.indices = haylen::core::ContractValues::toC(value.indices);
            result.submeshes = value.submeshes.data();
            result.submeshesCount = value.submeshes.size();
            result.screenSizes = value.screenSizes.data();
            result.screenSizesCount = value.screenSizes.size();
            result.levelErrors = value.levelErrors.data();
            result.levelErrorsCount = value.levelErrors.size();
            result.morphTargets = value.morphTargets.data();
            result.morphTargetsCount = value.morphTargets.size();
            result.generateNormals = value.generateNormals;
            result.smoothingAngle = value.smoothingAngle;
            result.generateTangents = value.generateTangents;
            result.dynamic = value.dynamic;
            result.pickable = value.pickable;
            result.keepData = value.keepData;
            result.motion = value.motion;
            result.shadowVolume = value.shadowVolume;
            result.layout = static_cast<std::uint32_t>(value.layout);
            result.setsBounds = value.setsBounds;
            result.bounds = haylen::core::ContractValues::toC(value.bounds);
            result.discardContent = value.discardContent;
            result.label = haylen::core::ContractValues::toC(value.label);
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenGraphics3DMeshes3DOptions& value) noexcept {
            Options result;
            result.vertexCount = value.vertexCount;
            result.attributes = value.attributesCount == 0 ? std::span<const HaylenGraphics3DMeshes3DAttribute>() : std::span<const HaylenGraphics3DMeshes3DAttribute>(value.attributes, value.attributesCount);
            result.indexType = static_cast<haylen::gpu::IndexType>(value.indexType);
            result.indices = haylen::core::ContractValues::fromC(value.indices);
            result.submeshes = value.submeshesCount == 0 ? std::span<const HaylenGraphics3DMeshes3DSubmesh>() : std::span<const HaylenGraphics3DMeshes3DSubmesh>(value.submeshes, value.submeshesCount);
            result.screenSizes = value.screenSizesCount == 0 ? std::span<const float>() : std::span<const float>(value.screenSizes, value.screenSizesCount);
            result.levelErrors = value.levelErrorsCount == 0 ? std::span<const float>() : std::span<const float>(value.levelErrors, value.levelErrorsCount);
            result.morphTargets = value.morphTargetsCount == 0 ? std::span<const HaylenGraphics3DMeshes3DMorphTarget>() : std::span<const HaylenGraphics3DMeshes3DMorphTarget>(value.morphTargets, value.morphTargetsCount);
            result.generateNormals = value.generateNormals;
            result.smoothingAngle = value.smoothingAngle;
            result.generateTangents = value.generateTangents;
            result.dynamic = value.dynamic;
            result.pickable = value.pickable;
            result.keepData = value.keepData;
            result.motion = value.motion;
            result.shadowVolume = value.shadowVolume;
            result.layout = static_cast<Meshes3DClient::Layout>(value.layout);
            result.setsBounds = value.setsBounds;
            result.bounds = haylen::core::ContractValues::fromC(value.bounds);
            result.discardContent = value.discardContent;
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.next = value.header.next;
            return result;
        }
    };

    // What a mesh is now.
    struct Description {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_MESHES3D_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.Meshes3D.Description";

        std::uint32_t vertexCount{};
        std::uint32_t indexCount{};
        std::uint32_t submeshes{};
        std::uint32_t levels{};
        std::uint32_t morphTargets{};
        haylen::math::Box3D bounds{};
        bool dynamic{};
        bool skinned{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DMeshes3DDescription toC(const Description& value) noexcept {
            HaylenGraphics3DMeshes3DDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.vertexCount = value.vertexCount;
            result.indexCount = value.indexCount;
            result.submeshes = value.submeshes;
            result.levels = value.levels;
            result.morphTargets = value.morphTargets;
            result.bounds = haylen::core::ContractValues::toC(value.bounds);
            result.dynamic = value.dynamic;
            result.skinned = value.skinned;
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenGraphics3DMeshes3DDescription& value) noexcept {
            Description result;
            result.vertexCount = value.vertexCount;
            result.indexCount = value.indexCount;
            result.submeshes = value.submeshes;
            result.levels = value.levels;
            result.morphTargets = value.morphTargets;
            result.bounds = haylen::core::ContractValues::fromC(value.bounds);
            result.dynamic = value.dynamic;
            result.skinned = value.skinned;
            result.next = value.header.next;
            return result;
        }
    };

    // A mesh that a merge places. Several parts may name one mesh, such as the blocks of a wall.
    struct MergePart {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_MESHES3D_MERGE_PART_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.Meshes3D.MergePart";

        HaylenHandle mesh{};
        haylen::math::Mat4 transform{};
        std::span<const uint32_t> slots{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DMeshes3DMergePart toC(const MergePart& value) noexcept {
            HaylenGraphics3DMeshes3DMergePart result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.mesh = value.mesh;
            result.transform = haylen::core::ContractValues::toC(value.transform);
            result.slots = value.slots.data();
            result.slotsCount = value.slots.size();
            return result;
        }
        [[nodiscard]] static MergePart fromC(const HaylenGraphics3DMeshes3DMergePart& value) noexcept {
            MergePart result;
            result.mesh = value.mesh;
            result.transform = haylen::core::ContractValues::fromC(value.transform);
            result.slots = value.slotsCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.slots, value.slotsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // What a merge does with the triangles of its parts and how it makes the mesh. A struct of zeros joins the parts and changes nothing else. The steps run in the order of the fields: the weld, the simplification and the levels of detail.
    struct MergeOptions {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_MESHES3D_MERGE_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.Meshes3D.MergeOptions";

        bool weld{};
        float weldTolerance{};
        float attributeTolerance{};
        float ratio{};
        float maxError{};
        bool absoluteError{};
        bool lockBorder{};
        std::uint32_t levels{};
        float levelRatio{};
        float levelMaxError{};
        float screenSize{};
        bool pickable{};
        bool keepData{};
        bool shadowVolume{};
        Meshes3DClient::Layout layout{};
        bool discardContent{};
        std::string_view label{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DMeshes3DMergeOptions toC(const MergeOptions& value) noexcept {
            HaylenGraphics3DMeshes3DMergeOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.weld = value.weld;
            result.weldTolerance = value.weldTolerance;
            result.attributeTolerance = value.attributeTolerance;
            result.ratio = value.ratio;
            result.maxError = value.maxError;
            result.absoluteError = value.absoluteError;
            result.lockBorder = value.lockBorder;
            result.levels = value.levels;
            result.levelRatio = value.levelRatio;
            result.levelMaxError = value.levelMaxError;
            result.screenSize = value.screenSize;
            result.pickable = value.pickable;
            result.keepData = value.keepData;
            result.shadowVolume = value.shadowVolume;
            result.layout = static_cast<std::uint32_t>(value.layout);
            result.discardContent = value.discardContent;
            result.label = haylen::core::ContractValues::toC(value.label);
            return result;
        }
        [[nodiscard]] static MergeOptions fromC(const HaylenGraphics3DMeshes3DMergeOptions& value) noexcept {
            MergeOptions result;
            result.weld = value.weld;
            result.weldTolerance = value.weldTolerance;
            result.attributeTolerance = value.attributeTolerance;
            result.ratio = value.ratio;
            result.maxError = value.maxError;
            result.absoluteError = value.absoluteError;
            result.lockBorder = value.lockBorder;
            result.levels = value.levels;
            result.levelRatio = value.levelRatio;
            result.levelMaxError = value.levelMaxError;
            result.screenSize = value.screenSize;
            result.pickable = value.pickable;
            result.keepData = value.keepData;
            result.shadowVolume = value.shadowVolume;
            result.layout = static_cast<Meshes3DClient::Layout>(value.layout);
            result.discardContent = value.discardContent;
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.next = value.header.next;
            return result;
        }
    };

    // How a merge ended.
    struct Merged {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_MESHES3D_MERGED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.Meshes3D.Merged";

        Meshes3DClient::Outcome outcome{};
        HaylenHandle mesh{};
        float reachedError{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DMeshes3DMerged toC(const Merged& value) noexcept {
            HaylenGraphics3DMeshes3DMerged result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.outcome = static_cast<std::uint32_t>(value.outcome);
            result.mesh = value.mesh;
            result.reachedError = value.reachedError;
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Merged fromC(const HaylenGraphics3DMeshes3DMerged& value) noexcept {
            Merged result;
            result.outcome = static_cast<Meshes3DClient::Outcome>(value.outcome);
            result.mesh = value.mesh;
            result.reachedError = value.reachedError;
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics3d.Meshes3D";

    Meshes3DClient() = default;
    explicit Meshes3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DMeshes3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Meshes3DClient::Options& options) const {
        const HaylenGraphics3DMeshes3DOptions optionsValue = Meshes3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void updateVertices(HaylenHandle mesh, std::uint32_t firstVertex, std::uint32_t vertexCount, std::span<const HaylenGraphics3DMeshes3DAttribute> attributes) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->updateVertices(self, mesh, firstVertex, vertexCount, attributes.data(), attributes.size(), failure.getError());
        failure.check(code, kName, "updateVertices");
    }

    void updateIndices(HaylenHandle mesh, std::uint32_t firstIndex, haylen::gpu::IndexType indexType, std::span<const std::byte> indices) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->updateIndices(self, mesh, firstIndex, static_cast<std::uint32_t>(indexType), haylen::core::ContractValues::toC(indices), failure.getError());
        failure.check(code, kName, "updateIndices");
    }

    void setDrawRange(HaylenHandle mesh, std::uint32_t firstIndex, std::uint32_t indexCount) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setDrawRange(self, mesh, firstIndex, indexCount, failure.getError());
        failure.check(code, kName, "setDrawRange");
    }

    void clearDrawRange(HaylenHandle mesh) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->clearDrawRange(self, mesh, failure.getError());
        failure.check(code, kName, "clearDrawRange");
    }

    void setBounds(HaylenHandle mesh, haylen::math::Box3D bounds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setBounds(self, mesh, haylen::core::ContractValues::toC(bounds), failure.getError());
        failure.check(code, kName, "setBounds");
    }

    [[nodiscard]] Meshes3DClient::Description describe(HaylenHandle mesh) const {
        HaylenGraphics3DMeshes3DDescription result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->describe(self, mesh, &result, failure.getError());
        failure.check(code, kName, "describe");
        return Meshes3DClient::Description::fromC(result);
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle mesh) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, mesh, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, owner, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return result;
    }

    void release(HaylenHandle mesh) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, mesh, failure.getError());
        failure.check(code, kName, "release");
    }

    void merge(std::span<const HaylenGraphics3DMeshes3DMergePart> parts, const Meshes3DClient::MergeOptions& options, HaylenOwner owner, HaylenCallback merged) const {
        const HaylenGraphics3DMeshes3DMergeOptions optionsValue = Meshes3DClient::MergeOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->merge(self, parts.data(), parts.size(), &optionsValue, owner, merged, failure.getError());
        failure.check(code, kName, "merge");
    }

  private:
    const HaylenGraphics3DMeshes3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Meshes3DClient::Semantic> : EnumTable<haylen::graphics3d::Meshes3DClient::Semantic> {
    static constexpr std::array<Entry, 9> kNames{{{"position", Value::Position}, {"normal", Value::Normal}, {"tangent", Value::Tangent}, {"uv0", Value::Uv0}, {"uv1", Value::Uv1}, {"color", Value::Color}, {"joints", Value::Joints}, {"weights", Value::Weights}, {"barycentric", Value::Barycentric}}};
};

template <> struct EnumNames<haylen::graphics3d::Meshes3DClient::Format> : EnumTable<haylen::graphics3d::Meshes3DClient::Format> {
    static constexpr std::array<Entry, 6> kNames{{{"full", Value::Full}, {"half", Value::Half}, {"short", Value::Short}, {"byte", Value::Byte}, {"packed", Value::Packed}, {"octahedral", Value::Octahedral}}};
};

template <> struct EnumNames<haylen::graphics3d::Meshes3DClient::Layout> : EnumTable<haylen::graphics3d::Meshes3DClient::Layout> {
    static constexpr std::array<Entry, 2> kNames{{{"interleaved", Value::Interleaved}, {"separatePositions", Value::SeparatePositions}}};
};

template <> struct EnumNames<haylen::graphics3d::Meshes3DClient::Outcome> : EnumTable<haylen::graphics3d::Meshes3DClient::Outcome> {
    static constexpr std::array<Entry, 2> kNames{{{"completed", Value::Completed}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
