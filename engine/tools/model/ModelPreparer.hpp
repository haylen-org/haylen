#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/gltf/Document.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "model/ClipPreparer.hpp"
#include "model/GltfRepacker.hpp"
#include "model/ImagePreparer.hpp"
#include "model/MaterialShaderWriter.hpp"

namespace haylen::tools::model {

// Prepares the meshes of a glTF file of an app for the devices that draw it, as the `models` profiles of `haylen.json` ask: it welds the vertices that hold the same values, gives the meshes the tangents and the coordinates of lightmaps that they lack, orders their triangles and vertices for the GPU, adds levels of detail through `MSFT_lod`, keeps the attributes in fewer bits through `KHR_mesh_quantization` and compresses the buffers through `KHR_meshopt_compression`, cuts and lightens its animations through `ClipPreparer`, encodes the images inside it through `ImagePreparer`, turns the procedural graphs of its materials into the material graphs of surface shaders through `MaterialShaderWriter`, keeps its origin and its license through `ModelMetadata` and writes it as one GLB file, or as a `.gltf` file with its one buffer beside it. A mesh of `EXT_mesh_manifold` stays a closed solid: its vertices weld only where every value is the same, its manifold follows the prepared vertices and the indices of its primitives share one buffer view, while its levels of detail are no solids. A mesh whose primitives draw points or lines, or hold attributes that the meshes of Haylen do not keep, such as a third set of texture coordinates, or whose manifold keeps apart vertices at one position, stays as it is, and the result names it with the reason. Throws `std::invalid_argument` with a sentence that names the file for an output that is no glTF file and a share of a level outside 0 to 1, and the errors of the glTF reader, of `GltfRepacker`, of `ClipPreparer` and of `ImagePreparer` for a file they refuse.
class ModelPreparer final {
  public:
    enum class Compression : std::uint8_t {
        None,
        Meshopt,
    };

    // What a preparation does, each off by default. The type `ModelPreparation` of the type registry describes them.
    struct Options {
        bool weld = false;
        bool optimize = false;
        bool quantize = false;
        Compression compress = Compression::None;
        bool tangents = false;
        bool lightmapUvs = false;
        bool stream = false;
        bool proceduralShaders = false;

        static void describe(core::TypeBuilder<Options>& type);
    };

    // What became of one mesh: its vertices and triangles before and after and the levels of detail it gained, or the reason it stayed as it was.
    struct Mesh {
        std::size_t mesh = 0;
        std::size_t verticesBefore = 0;
        std::size_t vertices = 0;
        std::size_t trianglesBefore = 0;
        std::size_t triangles = 0;
        std::size_t levels = 0;
        std::string kept;
    };

    struct Request {
        // The app folder, whose content holds the model, and the path of the model in it.
        std::filesystem::path app;
        std::string model;
        // The file to write, a `.glb` file or a `.gltf` file, whose buffer lies beside it under its name with `.bin` after it.
        std::filesystem::path output;
        // The path of the file of the app that the model comes from, which its metadata keeps, such as `models/ship.fbx` of a model that the build converted.
        std::string source;
        Options options;
        // The shares of the triangles of each mesh that its coarser levels keep, in order, such as 0.5 and then 0.25.
        std::vector<double> levels;
        ClipPreparer::Options clips;
        // How the images inside the file encode, or none to keep them as they are.
        std::optional<ImagePreparer::Options> images;
    };

    // What a preparation did to each mesh, when it prepares meshes, to each image and to each material with procedural graphs, with the bytes of the file and of the buffers beside it before and after.
    struct Result {
        std::vector<Mesh> meshes;
        std::vector<ImagePreparer::Image> images;
        std::vector<MaterialShaderWriter::Material> materials;
        std::size_t animations = 0;
        std::size_t bytesBefore = 0;
        std::size_t bytes = 0;
    };

    // The vertex attributes of glTF that a mesh of Haylen keeps, which a prepared mesh writes again.
    static constexpr std::array<std::string_view, 8> kAttributes{"POSITION", "NORMAL", "TANGENT", "TEXCOORD_0", "TEXCOORD_1", "COLOR_0", "JOINTS_0", "WEIGHTS_0"};

    // Prepares a model, whose output may be the file itself. The same request writes the same bytes.
    [[nodiscard]] static Result prepare(const Request& request);

    // Writes a file name as the URI of a glTF file names it, with every byte that a URI keeps for itself as `%` and its two hexadecimal digits.
    [[nodiscard]] static std::string toUri(std::string_view name);

  private:
    // A mesh that the preparation writes again.
    struct Prepared {
        std::size_t mesh = 0;
        graphics3d::MeshData3D data;
    };

    static void checkLevels(std::span<const double> levels);
    [[nodiscard]] static bool changesMeshes(const Request& request) noexcept;
    // Prepares the meshes of the document into the file of the repacker, and returns the meshes that name their new accessors.
    [[nodiscard]] static std::set<std::size_t> prepareMeshes(GltfRepacker& repacker, const gltf::Document& document, const Request& request, Result& result);
    // Writes the file in the form that its extension names and returns its bytes with those of its buffer.
    static std::size_t writeFile(GltfRepacker::File file, const std::filesystem::path& output);
    [[nodiscard]] static std::string findReason(const gltf::Document& document, std::size_t mesh);
    [[nodiscard]] static bool joinsByPosition(const gltf::Document& document, const gltf::Mesh& mesh);
    [[nodiscard]] static std::size_t findJointCount(const gltf::Document& document, std::size_t mesh);
    [[nodiscard]] static bool hasLevels(const gltf::Document& document, std::size_t mesh);
    [[nodiscard]] static graphics3d::MeshData3D transform(graphics3d::MeshData3D data, const Options& options, std::span<const double> levels, bool levelsAllowed, bool manifold);
    static void addLevels(graphics3d::MeshData3D& data, std::span<const double> levels);
    [[nodiscard]] static graphics3d::MeshData3D extractLevel(const graphics3d::MeshData3D& data, std::size_t level);
    [[nodiscard]] static std::vector<std::size_t> writeMesh(GltfRepacker& repacker, const gltf::Document& document, const Prepared& prepared, const Options& options);
    [[nodiscard]] static core::Json writePrimitives(GltfRepacker& repacker, const core::Json& original, const graphics3d::MeshData3D& data, std::span<const graphics3d::MeshData3D::Submesh> submeshes, const core::Json& attributes, const core::Json& targets, GltfRepacker::Use use);
    static void writeManifold(GltfRepacker& repacker, core::Json& mesh, const graphics3d::MeshData3D& data, std::size_t positions);
    [[nodiscard]] static core::Json writePrimitive(const core::Json& original, const core::Json& attributes, std::size_t indices, const core::Json& targets);
    [[nodiscard]] static core::Json writeAttributes(GltfRepacker& repacker, const graphics3d::MeshData3D& data, bool quantize);
    [[nodiscard]] static core::Json writeTargets(GltfRepacker& repacker, const graphics3d::MeshData3D& data);
    [[nodiscard]] static GltfRepacker::Data writeIntegers(std::span<const std::uint32_t> values, std::uint32_t highest, GltfRepacker::Use use);
    [[nodiscard]] static GltfRepacker::Data writeFloats(std::span<const float> values, gltf::Accessor::Type type, std::size_t count, bool bounds);
    [[nodiscard]] static GltfRepacker::Data writeNormalized(std::span<const float> values, gltf::Accessor::Type type, std::size_t count, gltf::Accessor::ComponentType componentType);
    [[nodiscard]] static GltfRepacker::Data writeWeights(std::span<const math::Vec4> weights);
    [[nodiscard]] static GltfRepacker::Data writeJoints(std::span<const std::array<std::uint16_t, 4>> joints);
    template <typename T> [[nodiscard]] static std::vector<std::uint8_t> asBytes(std::span<const T> values) {
        const std::span<const std::byte> bytes = std::as_bytes(values);
        const auto* first = reinterpret_cast<const std::uint8_t*>(bytes.data());
        return {first, first + bytes.size()};
    }
    // The floats of a list of vectors or colors, which hold floats alone.
    template <typename T> [[nodiscard]] static std::span<const float> asFloats(const std::vector<T>& values) noexcept {
        return {reinterpret_cast<const float*>(values.data()), values.size() * sizeof(T) / sizeof(float)};
    }
};

} // namespace haylen::tools::model

namespace haylen::core {

template <> struct EnumNames<haylen::tools::model::ModelPreparer::Compression> : EnumTable<haylen::tools::model::ModelPreparer::Compression> {
    static constexpr std::array<Entry, 2> kNames{{{"none", Value::None}, {"meshopt", Value::Meshopt}}};
};

} // namespace haylen::core
