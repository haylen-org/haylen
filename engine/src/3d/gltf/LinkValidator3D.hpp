#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/gltf/Diagnostics3D.hpp"
#include "haylen/3d/gltf/GltfAnimationPointer3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfLimits3D.hpp"

namespace haylen::gltf {

// Checks the rules of glTF 2.0 between the objects of a document: the formats that each use of an accessor takes, the buffer views that hold one kind of data, the attributes and morph targets of primitives, the hierarchy of nodes and scenes, skins and their joints, and the channels and samplers of animations. It fills the parent of every node.
class LinkValidator3D final {
  public:
    static void validate(GltfDocument3D& document, const GltfLimits3D& limits, const Diagnostics3D& diagnostics);

  private:
    // The one kind of data that a buffer view used by vertices, indices or inverse bind matrices holds, or the image, the video, the sound, the light profile or the compressed splats that take a buffer view as a whole.
    enum class ViewUse : std::uint8_t {
        None,
        Vertices,
        Indices,
        InverseBindMatrices,
        Image,
        Video,
        Sound,
        LightProfile,
        Splats,
        PointOctree,
        Other,
    };

    // The effective formats that one use of an accessor takes.
    struct Format {
        GltfAccessor3D::Type type;
        GltfAccessor3D::ComponentType componentType;
        bool normalized;
    };

    // The semantic of an attribute as the tables of glTF name it, such as `TEXCOORD` with the index 1 for `TEXCOORD_1`.
    struct Semantic {
        std::string base;
        std::uint32_t index = 0;
        bool indexed = false;
        bool splat = false;
    };

    // The pointers that the channels of one animation name, as a tree of their parts: the place of each part under the place of the part before it, and whether a pointer ends at each place.
    struct TargetTree {
        std::map<std::pair<std::size_t, std::string>, std::size_t> parts{};
        std::vector<bool> ends{false};
    };

    // The formats that `KHR_mesh_quantization` adds to the attributes of meshes and of morph targets.
    static constexpr std::array<Format, 8> kQuantizedPositions{{{GltfAccessor3D::Type::Vec3, GltfAccessor3D::ComponentType::Byte, false}, {GltfAccessor3D::Type::Vec3, GltfAccessor3D::ComponentType::Byte, true}, {GltfAccessor3D::Type::Vec3, GltfAccessor3D::ComponentType::UnsignedByte, false}, {GltfAccessor3D::Type::Vec3, GltfAccessor3D::ComponentType::UnsignedByte, true}, {GltfAccessor3D::Type::Vec3, GltfAccessor3D::ComponentType::Short, false}, {GltfAccessor3D::Type::Vec3, GltfAccessor3D::ComponentType::Short, true}, {GltfAccessor3D::Type::Vec3, GltfAccessor3D::ComponentType::UnsignedShort, false}, {GltfAccessor3D::Type::Vec3, GltfAccessor3D::ComponentType::UnsignedShort, true}}};
    static constexpr std::array<Format, 4> kQuantizedMorphPositions{{{GltfAccessor3D::Type::Vec3, GltfAccessor3D::ComponentType::Byte, false}, {GltfAccessor3D::Type::Vec3, GltfAccessor3D::ComponentType::Byte, true}, {GltfAccessor3D::Type::Vec3, GltfAccessor3D::ComponentType::Short, false}, {GltfAccessor3D::Type::Vec3, GltfAccessor3D::ComponentType::Short, true}}};
    static constexpr std::array<Format, 2> kQuantizedDirections{{{GltfAccessor3D::Type::Vec3, GltfAccessor3D::ComponentType::Byte, true}, {GltfAccessor3D::Type::Vec3, GltfAccessor3D::ComponentType::Short, true}}};
    static constexpr std::array<Format, 2> kQuantizedTangents{{{GltfAccessor3D::Type::Vec4, GltfAccessor3D::ComponentType::Byte, true}, {GltfAccessor3D::Type::Vec4, GltfAccessor3D::ComponentType::Short, true}}};
    static constexpr std::array<Format, 6> kQuantizedTexcoords{{{GltfAccessor3D::Type::Vec2, GltfAccessor3D::ComponentType::Byte, false}, {GltfAccessor3D::Type::Vec2, GltfAccessor3D::ComponentType::Byte, true}, {GltfAccessor3D::Type::Vec2, GltfAccessor3D::ComponentType::UnsignedByte, false}, {GltfAccessor3D::Type::Vec2, GltfAccessor3D::ComponentType::Short, false}, {GltfAccessor3D::Type::Vec2, GltfAccessor3D::ComponentType::Short, true}, {GltfAccessor3D::Type::Vec2, GltfAccessor3D::ComponentType::UnsignedShort, false}}};
    static constexpr std::array<Format, 2> kQuantizedMorphTexcoords{{{GltfAccessor3D::Type::Vec2, GltfAccessor3D::ComponentType::Byte, false}, {GltfAccessor3D::Type::Vec2, GltfAccessor3D::ComponentType::Short, false}}};

    LinkValidator3D(GltfDocument3D& target, const GltfLimits3D& readerLimits, const Diagnostics3D& documentDiagnostics);

    void validateMeshes();
    void validatePrimitive(const GltfMesh3D::Primitive& primitive, const std::string& owner);

    // The sets of texture coordinates that the textures of a material read.
    [[nodiscard]] const std::set<std::uint32_t>& getCoordinateSets(std::size_t material);
    void validateManifold(const GltfMesh3D& mesh, const std::string& owner);
    void validateAttributes(const std::vector<GltfMesh3D::Attribute>& attributes, const std::string& owner, bool morph);
    void validateNodes();

    // Finds the root of every node and refuses a tree deeper than the limits allow.
    void findRoots();
    void validateInstances(const GltfNode3D& node, std::size_t index);
    void validateProbes(const GltfNode3D& node, std::size_t index);

    // Fails for a face of a cube of light in a format that takes an extension of the file.
    void validateFaces(const std::array<std::size_t, 6>& faces, const std::string& owner) const;
    void validateSkins();
    void validateSkinnedScenes();
    void validateAnimations();
    void requireOneTarget(TargetTree& targets, const std::string& target, const std::string& owner) const;
    [[nodiscard]] std::uint64_t validateTarget(const GltfAnimationPointer3D& pointer, const std::string& target, const std::string& owner) const;
    void requireIndex(std::size_t index, std::size_t count, std::string_view kind, const std::string& owner) const;
    void requireValues(const GltfAnimationPointer3D& pointer, const GltfAnimation3D::Sampler& sampler, const std::string& owner) const;
    [[nodiscard]] static GltfAnimationPointer3D::Property getNodeProperty(GltfAnimation3D::Path path) noexcept;
    void validateTextures();
    void validateImageLights();

    // What a buffer view of a use that takes it as a whole holds, or nothing for a use that accessors divide.
    [[nodiscard]] static std::string_view describeWhole(ViewUse use) noexcept;

    // Gives the buffer views that the images, the videos, the sounds or the light profiles of the document take as a whole their use.
    template <typename Item> void useWholeViews(const std::vector<Item>& items, ViewUse use, std::string_view kind);
    void useView(std::size_t view, ViewUse use, const std::string& owner);
    void useAccessorView(std::size_t accessor, ViewUse use, const std::string& owner);
    void requireFormat(std::size_t accessor, std::initializer_list<Format> formats, const std::string& owner, std::span<const Format> quantizedFormats = {}) const;
    void requireNoStrideOrTarget(std::size_t accessor, const std::string& owner, bool allowTarget) const;

    // Returns nothing for an application-specific attribute, whose name starts with an underscore.
    [[nodiscard]] std::optional<Semantic> parseSemantic(std::string_view name, const std::string& owner, bool morph) const;
    void validateSplatAttribute(const GltfMesh3D::Attribute& attribute, const std::string& owner) const;
    [[nodiscard]] static bool isSplatCoefficient(std::string_view name);
    // Tells whether a mode joins a count of vertices into whole points, lines or triangles.
    [[nodiscard]] static bool joins(GltfMesh3D::Primitive::Mode mode, std::uint64_t count) noexcept;
    [[nodiscard]] bool isAncestor(std::size_t ancestor, std::size_t node) const noexcept;

    GltfDocument3D& document;
    const GltfLimits3D& limits;
    const Diagnostics3D& diagnostics;
    std::vector<std::size_t> roots;

    // The morph targets of each mesh, and what `getCoordinateSets` read of each material.
    std::vector<std::size_t> targetCounts;
    std::vector<std::optional<std::set<std::uint32_t>>> coordinateSets;
    std::vector<ViewUse> viewUses;
    std::vector<std::optional<std::size_t>> attributeViewAccessors;
    // Whether the file uses `KHR_mesh_quantization`, whose formats its attributes may take.
    bool quantized = false;
    // Whether the file requires `KHR_accessor_float64`, whose doubles go wherever floats go.
    bool doubles = false;
};

} // namespace haylen::gltf
