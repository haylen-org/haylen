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

#include "3d/gltf/Diagnostics.hpp"
#include "haylen/3d/gltf/AnimationPointer.hpp"
#include "haylen/3d/gltf/Document.hpp"
#include "haylen/3d/gltf/Limits.hpp"

namespace haylen::gltf {

// Checks the rules of glTF 2.0 between the objects of a document: the formats that each use of an accessor takes, the buffer views that hold one kind of data, the attributes and morph targets of primitives, the hierarchy of nodes and scenes, skins and their joints, and the channels and samplers of animations. It fills the parent of every node.
class LinkValidator final {
  public:
    static void validate(Document& document, const Limits& limits, const Diagnostics& diagnostics);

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
        Accessor::Type type;
        Accessor::ComponentType componentType;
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
    static constexpr std::array<Format, 8> kQuantizedPositions{{{Accessor::Type::Vec3, Accessor::ComponentType::Byte, false}, {Accessor::Type::Vec3, Accessor::ComponentType::Byte, true}, {Accessor::Type::Vec3, Accessor::ComponentType::UnsignedByte, false}, {Accessor::Type::Vec3, Accessor::ComponentType::UnsignedByte, true}, {Accessor::Type::Vec3, Accessor::ComponentType::Short, false}, {Accessor::Type::Vec3, Accessor::ComponentType::Short, true}, {Accessor::Type::Vec3, Accessor::ComponentType::UnsignedShort, false}, {Accessor::Type::Vec3, Accessor::ComponentType::UnsignedShort, true}}};
    static constexpr std::array<Format, 4> kQuantizedMorphPositions{{{Accessor::Type::Vec3, Accessor::ComponentType::Byte, false}, {Accessor::Type::Vec3, Accessor::ComponentType::Byte, true}, {Accessor::Type::Vec3, Accessor::ComponentType::Short, false}, {Accessor::Type::Vec3, Accessor::ComponentType::Short, true}}};
    static constexpr std::array<Format, 2> kQuantizedDirections{{{Accessor::Type::Vec3, Accessor::ComponentType::Byte, true}, {Accessor::Type::Vec3, Accessor::ComponentType::Short, true}}};
    static constexpr std::array<Format, 2> kQuantizedTangents{{{Accessor::Type::Vec4, Accessor::ComponentType::Byte, true}, {Accessor::Type::Vec4, Accessor::ComponentType::Short, true}}};
    static constexpr std::array<Format, 6> kQuantizedTexcoords{{{Accessor::Type::Vec2, Accessor::ComponentType::Byte, false}, {Accessor::Type::Vec2, Accessor::ComponentType::Byte, true}, {Accessor::Type::Vec2, Accessor::ComponentType::UnsignedByte, false}, {Accessor::Type::Vec2, Accessor::ComponentType::Short, false}, {Accessor::Type::Vec2, Accessor::ComponentType::Short, true}, {Accessor::Type::Vec2, Accessor::ComponentType::UnsignedShort, false}}};
    static constexpr std::array<Format, 2> kQuantizedMorphTexcoords{{{Accessor::Type::Vec2, Accessor::ComponentType::Byte, false}, {Accessor::Type::Vec2, Accessor::ComponentType::Short, false}}};

    LinkValidator(Document& target, const Limits& readerLimits, const Diagnostics& documentDiagnostics);

    void validateMeshes();
    void validatePrimitive(const Mesh::Primitive& primitive, const std::string& owner);

    // The sets of texture coordinates that the textures of a material read.
    [[nodiscard]] const std::set<std::uint32_t>& getCoordinateSets(std::size_t material);
    void validateManifold(const Mesh& mesh, const std::string& owner);
    void validateAttributes(const std::vector<Mesh::Attribute>& attributes, const std::string& owner, bool morph);
    void validateNodes();

    // Finds the root of every node and refuses a tree deeper than the limits allow.
    void findRoots();
    void validateInstances(const Node& node, std::size_t index);
    void validateProbes(const Node& node, std::size_t index);

    // Fails for a face of a cube of light in a format that takes an extension of the file.
    void validateFaces(const std::array<std::size_t, 6>& faces, const std::string& owner) const;
    void validateSkins();
    void validateSkinnedScenes();
    void validateAnimations();
    void requireOneTarget(TargetTree& targets, const std::string& target, const std::string& owner) const;
    [[nodiscard]] std::uint64_t validateTarget(const AnimationPointer& pointer, const std::string& target, const std::string& owner) const;
    void requireIndex(std::size_t index, std::size_t count, std::string_view kind, const std::string& owner) const;
    void requireValues(const AnimationPointer& pointer, const Animation::Sampler& sampler, const std::string& owner) const;
    [[nodiscard]] static AnimationPointer::Property getNodeProperty(Animation::Path path) noexcept;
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
    void validateSplatAttribute(const Mesh::Attribute& attribute, const std::string& owner) const;
    [[nodiscard]] static bool isSplatCoefficient(std::string_view name);
    // Tells whether a mode joins a count of vertices into whole points, lines or triangles.
    [[nodiscard]] static bool joins(Mesh::Primitive::Mode mode, std::uint64_t count) noexcept;
    [[nodiscard]] bool isAncestor(std::size_t ancestor, std::size_t node) const noexcept;

    Document& document;
    const Limits& limits;
    const Diagnostics& diagnostics;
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
