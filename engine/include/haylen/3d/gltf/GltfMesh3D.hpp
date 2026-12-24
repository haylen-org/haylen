#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::gltf {

class MeshSource3D;
class PointSource3D;

// Geometry that nodes place in a scene: a list of primitives that each draw with one material, with the default weights of its morph targets.
struct GltfMesh3D {
    // An attribute of the vertices, such as `POSITION` or `TEXCOORD_1`, and the accessor of its values.
    struct Attribute {
        std::string name;
        std::size_t accessor = 0;

        // Returns the accessor of an attribute of a list sorted by name, or nothing when the list lacks it.
        [[nodiscard]] static std::optional<std::size_t> find(std::span<const Attribute> attributes, std::string_view attribute) noexcept;

        friend bool operator==(const Attribute&, const Attribute&) = default;
    };

    // One draw of a mesh: the vertices in attributes, the order that indices give them, how they join and the differences of each morph target.
    struct Primitive {
        enum class Mode : std::uint8_t {
            Points,
            Lines,
            LineLoop,
            LineStrip,
            Triangles,
            TriangleStrip,
            TriangleFan,
        };

        // The mesh of the extension `KHR_draco_mesh_compression` that the attributes and the indices of the primitive decode from: the buffer view of its Draco data and the id that the data gives each attribute it holds.
        struct Draco {
            struct Attribute {
                std::string name;
                std::uint32_t id = 0;
            };

            std::size_t bufferView = 0;
            std::vector<Attribute> attributes;
        };

        // A material that the primitive draws with in some variants of the materials of the document, which the extension `KHR_materials_variants` names, by their places among the variants of the document.
        struct VariantMaterial {
            std::size_t material = 0;
            std::vector<std::size_t> variants;
            std::string name;
        };

        // The gaussian splats of the extension `KHR_gaussian_splatting`, which draw each point of the primitive as an ellipsoid of its rotation, its scale, its opacity and the color of its spherical harmonics, which its attributes give under the names of the extension, in the color space that the extension names, with the highest degree of spherical harmonics whose every coefficient the attributes hold. The extension `KHR_gaussian_splatting_compression_spz_2` gives the splats as a file of SPZ in a buffer view instead, in the axes of glTF, whose values take the place of the attributes, which then only tell what the file holds.
        struct GaussianSplatting {
            enum class ColorSpace : std::uint8_t {
                SrgbRec709Display,
                LinRec709Display,
            };

            static constexpr std::string_view kRotation = "KHR_gaussian_splatting:ROTATION";
            static constexpr std::string_view kScale = "KHR_gaussian_splatting:SCALE";
            static constexpr std::string_view kOpacity = "KHR_gaussian_splatting:OPACITY";
            static constexpr std::string_view kPrefix = "KHR_gaussian_splatting:";
            static constexpr int kMaxDegree = 3;

            ColorSpace colorSpace = ColorSpace::SrgbRec709Display;
            int degree = 0;
            std::optional<std::size_t> spzBufferView;

            // The name of the attribute of a coefficient of a degree of the spherical harmonics, such as `KHR_gaussian_splatting:SH_DEGREE_1_COEF_2`, whose coefficients run from 0 to twice the degree.
            [[nodiscard]] static std::string getCoefficient(int level, int coefficient);
        };

        // The octree of the extension `HAYLEN_point_octree`, which the build gives a large cloud of points, so a view reads and draws only the points that it can tell apart. The points of the primitive then stand in the order of the nodes of the octree, whose table a buffer view holds with four bytes for each node, and the cube of its root lies between `corner` and `corner` plus `size` along each axis.
        struct PointOctree {
            std::size_t bufferView = 0;
            math::Vec3 corner{};
            float size = 0.0F;

            // What reads the points of a node from the file that `GltfReader3D::InPlace::points` leaves them in, or null for points that the document holds. The accessors that only such points read then hold no buffer view, while their counts and bounds stay.
            std::shared_ptr<const PointSource3D> source;
        };

        // The attributes in the order of their names.
        std::vector<Attribute> attributes;
        std::optional<std::size_t> indices;
        std::optional<std::size_t> material;
        Mode mode = Mode::Triangles;
        std::vector<std::vector<Attribute>> targets;
        std::optional<Draco> draco;
        std::vector<VariantMaterial> variantMaterials;
        std::optional<GaussianSplatting> gaussianSplatting;
        std::optional<PointOctree> octree;
        core::Json extras;
        core::Json extensions;

        // Returns the accessor of an attribute, or nothing when the primitive lacks it.
        [[nodiscard]] std::optional<std::size_t> findAttribute(std::string_view attribute) const noexcept;

        // Returns the material that the primitive draws with in a variant of the materials of the document, its own material when no mapping names the variant, or nothing for the default material of glTF.
        [[nodiscard]] std::optional<std::size_t> findMaterial(std::size_t variant) const noexcept;
    };

    // The solid that `EXT_mesh_manifold` marks a mesh as: the primitive of triangles whose indices join the positions of the mesh into a closed surface, where every edge of a triangle meets the same edge of exactly one other triangle the other way, and the merges that turn the indices of the primitives into those indices, the place in the indices of the primitives one after another and the vertex that takes its place there, both or none.
    struct Manifold {
        Primitive primitive;
        std::optional<std::size_t> mergeIndices{};
        std::optional<std::size_t> mergeValues{};
    };

    std::string name;
    std::vector<Primitive> primitives;
    std::vector<float> weights;
    std::optional<Manifold> manifold;

    // What reads the bytes of a mesh of a finer level of detail that `GltfReader3D::InPlace::meshes` leaves in its file. The accessors that only such meshes read then hold no buffer view, while their counts and bounds stay.
    std::shared_ptr<const MeshSource3D> source;
    core::Json extras;
    core::Json extensions;

    // The morph targets of the mesh, which every primitive that has targets holds as many of.
    [[nodiscard]] std::size_t getTargetCount() const noexcept;
};

} // namespace haylen::gltf

namespace haylen::core {

template <> struct EnumNames<haylen::gltf::GltfMesh3D::Primitive::GaussianSplatting::ColorSpace> : EnumTable<haylen::gltf::GltfMesh3D::Primitive::GaussianSplatting::ColorSpace> {
    static constexpr std::array<Entry, 2> kNames{{{"srgbRec709Display", Value::SrgbRec709Display}, {"linRec709Display", Value::LinRec709Display}}};
};

template <> struct EnumNames<haylen::gltf::GltfMesh3D::Primitive::Mode> : EnumTable<haylen::gltf::GltfMesh3D::Primitive::Mode> {
    static constexpr std::array<Entry, 7> kNames{{{"points", Value::Points}, {"lines", Value::Lines}, {"lineLoop", Value::LineLoop}, {"lineStrip", Value::LineStrip}, {"triangles", Value::Triangles}, {"triangleStrip", Value::TriangleStrip}, {"triangleFan", Value::TriangleFan}}};
};

} // namespace haylen::core
