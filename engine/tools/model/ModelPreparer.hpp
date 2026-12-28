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

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/io/Package.hpp"
#include "model/ClipPreparer.hpp"
#include "model/GltfRepacker.hpp"
#include "model/ImagePreparer.hpp"
#include "model/MaterialShaderWriter.hpp"
#include "model/PointPreparer.hpp"
#include "model/SkinPoses.hpp"

namespace haylen::tools::model {

// Prepares the meshes of a glTF file of an app for the devices that draw it, as the `models` profiles of `haylen.json` ask: it welds the vertices that hold the same values, gives the meshes the tangents and the coordinates of lightmaps that they lack, orders their triangles and vertices for the GPU, adds levels of detail through `MSFT_lod`, keeps the attributes in fewer bits through `KHR_mesh_quantization` and compresses the buffers through `KHR_meshopt_compression`, splits its clouds of points into octrees through `PointPreparer`, cuts and lightens its animations through `ClipPreparer`, encodes the images inside it through `ImagePreparer`, turns the procedural graphs of its materials into the material graphs of surface shaders through `MaterialShaderWriter`, keeps its origin and its license through `ModelMetadata` and writes it as one GLB file, or as a `.gltf` file with its one buffer beside it. A mesh of `EXT_mesh_manifold` stays a closed solid: its vertices weld only where every value is the same, its manifold follows the prepared vertices and the indices of its primitives share one buffer view, while its levels of detail are no solids. A mesh whose clouds all hold an octree already keeps them. A mesh whose primitives draw points or lines, or hold attributes that the meshes of Haylen do not keep, such as a third set of texture coordinates, or whose manifold keeps apart vertices at one position, stays as it is, and the result names it with the reason. Throws `std::invalid_argument` with a sentence that names the file for an output that is no glTF file and a share of a level outside 0 to 1, and the errors of the glTF reader, of `GltfRepacker`, of `ClipPreparer` and of `ImagePreparer` for a file they refuse.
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
        // The longest side of the image of a lightmap and the space between its charts in texels, and the texels that a meter of the surface takes, where 0 fills a square image of that side.
        int lightmapResolution = 1024;
        int lightmapPadding = 2;
        float lightmapDensity = 0.0F;
        bool stream = false;
        bool proceduralShaders = false;

        static void describe(core::TypeBuilder<Options>& type);
    };

    // What became of one mesh: its vertices and triangles before and after, the levels of detail it gained and the size in texels of the image of the lightmap whose coordinates it gained, or the reason it stayed as it was.
    struct Mesh {
        std::size_t mesh = 0;
        std::size_t verticesBefore = 0;
        std::size_t vertices = 0;
        std::size_t trianglesBefore = 0;
        std::size_t triangles = 0;
        std::size_t levels = 0;
        int lightmapWidth = 0;
        int lightmapHeight = 0;
        std::string kept;

        // The triangles that a mesh with automatic levels keeps however far it is, when they are still many, or 0.
        std::size_t heavy = 0;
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
        // Whether each mesh gains the levels of detail that `LevelBuilder` finds for it, in place of those of `levels`.
        bool automaticLevels = false;
        // The count of points above which a cloud of points gains an octree, or none to leave every cloud as it is.
        std::optional<std::uint64_t> octreeAbove;
        ClipPreparer::Options clips;
        // How the images inside the file encode, or none to keep them as they are.
        std::optional<ImagePreparer::Options> images;
    };

    // What a preparation did to each mesh, when it prepares meshes, to each cloud of points that gained an octree, to each image and to each material with procedural graphs, and the extensions that it left out, with the bytes of the file and of the buffers beside it before and after.
    struct Result {
        std::vector<Mesh> meshes;
        std::vector<PointPreparer::Cloud> clouds;
        std::vector<ImagePreparer::Image> images;
        std::vector<MaterialShaderWriter::Material> materials;
        std::vector<std::string> droppedExtensions;
        std::size_t animations = 0;
        std::size_t bytesBefore = 0;
        std::size_t bytes = 0;
    };

    // Prepares a model, whose output may be the file itself. The same request writes the same bytes.
    [[nodiscard]] static Result prepare(const Request& request);

  private:
    // A mesh that the preparation writes again.
    struct Prepared {
        std::size_t mesh = 0;
        graphics3d::MeshData3D data{};
        int lightmapWidth = 0;
        int lightmapHeight = 0;
    };

    [[nodiscard]] static bool isUnprepared(const Request& request) noexcept;
    [[nodiscard]] static Result addLevelsAlone(const io::Package& package, const Request& request);
    static void checkLevels(std::span<const double> levels);
    [[nodiscard]] static bool changesMeshes(const Request& request) noexcept;
    // Prepares the meshes of the document into the file of the repacker, and returns the meshes that name their new accessors.
    [[nodiscard]] static std::set<std::size_t> prepareMeshes(GltfRepacker& repacker, const gltf::GltfDocument3D& document, const Request& request, Result& result);
    [[nodiscard]] static Prepared transform(std::size_t mesh, graphics3d::MeshData3D data, const Request& request, const SkinPoses& poses, bool levelsAllowed, bool manifold, std::string_view label);
    // Gives the mesh the coordinates of a lightmap, or fails with a sentence that names the mesh by its label and says what to change in the app.
    [[nodiscard]] static graphics3d::MeshTools3D::Unwrapped unwrap(const graphics3d::MeshData3D& data, const Options& options, std::string_view label);
    static void addLevels(graphics3d::MeshData3D& data, std::span<const double> levels);
    [[nodiscard]] static graphics3d::MeshData3D extractLevel(const graphics3d::MeshData3D& data, std::size_t level);
    [[nodiscard]] static std::vector<std::size_t> writeMesh(GltfRepacker& repacker, const gltf::GltfDocument3D& document, const Prepared& prepared, const Options& options);
};

} // namespace haylen::tools::model

namespace haylen::core {

template <> struct EnumNames<haylen::tools::model::ModelPreparer::Compression> : EnumTable<haylen::tools::model::ModelPreparer::Compression> {
    static constexpr std::array<Entry, 2> kNames{{{"none", Value::None}, {"meshopt", Value::Meshopt}}};
};

} // namespace haylen::core
