#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/gltf/MeshoptEncoder3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::tools::model {

// Writes a glTF file again with one buffer that holds only what the file still names: every accessor that its JSON keeps, written whole from the decoded document into a buffer view of its own, so the data that Draco, meshopt or a sparse part held comes out plain, every image and light profile that lies in a buffer view, and the accessors and images that a preparation adds. With compression, the buffer views of the accessors take `KHR_meshopt_compression` over a fallback buffer that holds no bytes, which the file then requires.
class GltfRepacker final {
  public:
    // What an accessor serves, which decides how its elements lie and how its view compresses: every element of the attribute of a vertex starts on four bytes, the indices of triangles compress as triangles, whose corners the codec may turn, the indices that something else names by their places, as the merges of a manifold do, compress in their exact order, and the attributes of points with an octree stay plain, since a view reads a part of them from the file.
    enum class Use : std::uint8_t {
        Vertices,
        Triangles,
        OrderedIndices,
        Points,
        Other,
    };

    // The elements of an accessor that a preparation adds, stored tightly in its component type.
    struct Data {
        gltf::GltfAccessor3D::ComponentType componentType = gltf::GltfAccessor3D::ComponentType::Float;
        gltf::GltfAccessor3D::Type type = gltf::GltfAccessor3D::Type::Scalar;
        bool normalized = false;
        std::uint64_t count = 0;
        std::vector<std::uint8_t> bytes;
        std::vector<double> min{};
        std::vector<double> max{};
        Use use = Use::Other;
    };

    // The written file: its JSON, whose first buffer names no bytes yet, and the bytes of that buffer, which are none for a file without data.
    struct File {
        core::Json json;
        std::vector<std::uint8_t> binary;
    };

    // Takes the document that the reader made of the file and the JSON of the file. An extension that the reader does not know stays with its data, unless a whole number in it may name an accessor or a buffer view, which the repacking moves without following it, so that extension goes out of the file.
    GltfRepacker(const gltf::GltfDocument3D& document, core::Json json);

    [[nodiscard]] core::Json& getJson() noexcept {
        return json;
    }

    // The extensions that went out of the file, in the order in which it lists them.
    [[nodiscard]] const std::vector<std::string>& getDroppedExtensions() const noexcept {
        return droppedExtensions;
    }

    // Adds an accessor and returns its index in the written file.
    [[nodiscard]] std::size_t add(Data data);

    // Adds accessors of one component type, one type and one use that lie one after another in one buffer view, as the indices of the primitives of a manifold mesh do, and returns their indices in the written file.
    [[nodiscard]] std::vector<std::size_t> addShared(std::vector<Data> parts);

    // Gives the copies of the mesh of a node an attribute of their own, one element for each copy, which starts with an underscore.
    void addCopyAttribute(std::size_t node, std::string_view attribute, Data data);

    // Adds a buffer view that one resource takes whole, such as the octree of points, and returns its index in the written file.
    [[nodiscard]] std::size_t addResource(std::vector<std::uint8_t> bytes);

    // Reads the elements of an accessor of the document in the numbers that it stores.
    [[nodiscard]] Data readAccessor(std::size_t accessor, Use use) const;

    // Leaves a primitive as the preparation wrote it into the JSON, whose accessors and buffer views are those that `add` and `addResource` returned.
    void replacePrimitive(std::size_t mesh, std::size_t primitive);

    // Gives an image the bytes of another encoding, which lie in a buffer view of the written file wherever the image lay.
    void replaceImage(std::size_t image, std::vector<std::uint8_t> bytes, std::string_view mimeType);

    // Leaves images that nothing names any longer out of the written file, whose other images move up to fill their places.
    void dropImages(const std::set<std::size_t>& images);

    // Gives the file other animations, whose samplers name the accessors that `add` returned.
    void replaceAnimations(core::Json animations);

    // Renames every accessor, image and light profile that the JSON names to its place in the written file, except what a preparation replaced, the primitives of `replacePrimitive` and the primitives and the manifolds of the meshes of `written`, which name the accessors that `add` returned, and returns the file. The indices of the primitives of a manifold mesh keep sharing one buffer view.
    [[nodiscard]] File write(const std::set<std::size_t>& written, bool compress);

    // Writes a file in the form that its extension names, a `.glb` file or a `.gltf` file whose buffer lies beside it under its name with `.bin` after it, and returns its bytes with those of its buffer.
    static std::size_t save(File file, const std::filesystem::path& output);

    // Writes a file name as the URI of a glTF file names it, with every byte that a URI keeps for itself as `%` and its two hexadecimal digits.
    [[nodiscard]] static std::string toUri(std::string_view name);

    // Adds an extension to the extensions that the file uses, and to those it requires when `required` is true.
    static void markExtension(core::Json& json, std::string_view extension, bool required);

    // Gives a file without scenes the one that readers show of it, which holds every root node of the document, so a scene or a node that a bake adds never hides the model.
    static void nameScene(core::Json& json, const gltf::GltfDocument3D& document);

    // Takes an extension out of the extensions that the file uses and requires.
    static void unmarkExtension(core::Json& json, std::string_view extension);

  private:
    // The extensions whose data the document holds decoded, which the written file no longer needs.
    static constexpr std::array<std::string_view, 3> kDecodedExtensions{"KHR_draco_mesh_compression", "EXT_meshopt_compression", "KHR_meshopt_compression"};

    // A buffer view of the written file: its bytes, the stride between elements, how many elements it holds and what they serve.
    struct View {
        std::vector<std::uint8_t> bytes;
        std::uint32_t stride = 0;
        std::uint64_t count = 0;
        Use use = Use::Other;
        // Whether the bytes are a file of their own, such as an image, which stays as it is.
        bool resource = false;
    };

    // Whether the data of an extension holds a whole number anywhere in a part of the file, whose `extras` belong to the app.
    [[nodiscard]] static bool holdsNumbers(const core::Json& part, const std::string& extension);
    [[nodiscard]] static bool holdsNumber(const core::Json& value);
    static void eraseExtension(core::Json& part, const std::string& extension);
    [[nodiscard]] std::size_t keep(std::size_t accessor, Use use);
    [[nodiscard]] std::size_t keepResource(std::size_t view);
    void renameMeshes(const std::set<std::size_t>& written);
    void renamePrimitive(core::Json& primitive, bool manifold);
    void renameManifold(core::Json& mesh);
    void renameSkins();
    void renameAnimations();
    void renameInstances();

    // Leaves the nodes that a preparation added after those of the document, whose probes name the accessors that `add` returned.
    void renameProbes();
    void renameImages();
    void renameFaces(const std::vector<std::size_t>& places);

    // Gives the items of a list of an extension of the document, such as its videos, the new places of the buffer views that they take as a whole.
    void renameResources(std::string_view extension, std::string_view list);
    void renameAttributes(core::Json& attributes, Use use);
    void renameView(core::Json& holder);
    [[nodiscard]] static core::Json describe(const Data& data, std::size_t view, std::size_t byteOffset);

    // Describes an accessor without a buffer view.
    [[nodiscard]] static core::Json describe(const Data& data);
    [[nodiscard]] static Data widen(Data data, gltf::GltfAccessor3D::ComponentType componentType);
    static void storeComponent(gltf::GltfAccessor3D::ComponentType componentType, double value, std::uint8_t* out);
    template <typename T> static void storeAs(double value, std::uint8_t* out) {
        const auto stored = static_cast<T>(value);
        std::memcpy(out, &stored, sizeof(T));
    }
    [[nodiscard]] static std::vector<std::uint8_t> spread(const Data& data, std::uint32_t stride);
    [[nodiscard]] static std::uint32_t getStride(const Data& data);
    [[nodiscard]] static gltf::MeshoptEncoder3D::Mode getMode(Use use) noexcept;
    [[nodiscard]] static bool compresses(const View& view) noexcept;
    [[nodiscard]] core::Json writeViews(bool compress, std::vector<std::uint8_t>& binary, std::uint64_t& fallback) const;
    static void pad(std::vector<std::uint8_t>& bytes, std::uint8_t value);

    // An attribute of the copies of a node that a preparation adds, with its accessor in the written file.
    struct CopyAttribute {
        std::size_t node = 0;
        std::string name{};
        std::size_t accessor = 0;
    };

    const gltf::GltfDocument3D& document;
    core::Json json;
    std::vector<std::string> droppedExtensions;
    std::vector<CopyAttribute> copyAttributes;
    std::vector<core::Json> describedAccessors;
    std::vector<View> views;
    std::map<std::pair<std::size_t, Use>, std::size_t> kept;
    std::map<std::size_t, std::size_t> keptResources;
    std::set<std::size_t> replacedImages;
    std::set<std::pair<std::size_t, std::size_t>> replacedPrimitives;
    std::set<std::size_t> droppedImages;
    bool animationsReplaced = false;
};

} // namespace haylen::tools::model
