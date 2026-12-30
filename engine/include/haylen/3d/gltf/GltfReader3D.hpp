#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/gltf/ExtensionSet3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfLimits3D.hpp"
#include "haylen/3d/gltf/GltfReadError3D.hpp"

namespace haylen::io {
class Package;
class PackageReader;
} // namespace haylen::io

namespace haylen::gltf {

class Diagnostics3D;

// Reads a glTF 2.0 file, a GLB file or a `.gltf` text file, into a document of CPU-side data, treating every byte as hostile. A file in a package reads its buffers and images from the binary chunk of the GLB file, from files beside it inside the package or from `data:` URIs, and bytes in memory read only a GLB file or a `.gltf` file whose resources are `data:` URIs. Reading runs in three steps, so a caller can bring the files beside a document onto the device between them: `open` reads the document and checks its shape and links, `loadResources` reads its buffers and images, and `finish` decodes the compressed streams of meshoptimizer and the meshes of Draco, checks the data of its accessors and hands the document out. Every step throws `GltfReadError3D` for a file that breaks a rule of glTF 2.0 or a limit. Opening and loading read files and belong on the I/O pool, and finishing is one pass over the data that belongs on the task pool.
class GltfReader3D final {
  public:
    // The extensions the reader knows besides the core of glTF 2.0, of which the reader decodes the compressed buffer views and meshes, takes the quantized attributes and reads the layers of materials and the texture transform into `GltfMaterial3D`, and the physics of `physics3d::GltfPhysics3D` reads the rigid bodies and the shapes. A file that requires any other extension fails with a sentence that names it, unless the caller names it among the extensions that its code reads, such as those of `gltf::GltfExtensions3D`, and other extensions that a file only uses are kept as their JSON.
    static constexpr std::array<std::string_view, 51> kSupportedExtensions{"EXT_lights_ies", "EXT_lights_image_based", "EXT_mesh_gpu_instancing", "EXT_mesh_manifold", "EXT_meshopt_compression", "EXT_texture_procedurals_mx_1_39", "EXT_texture_webp", "HAYLEN_impostor", "HAYLEN_light_probes", "HAYLEN_lightmap", "HAYLEN_lod_errors", "HAYLEN_material_shader", "HAYLEN_reflection_probe", "HAYLEN_point_octree", "KHR_accessor_float64", "KHR_animation_pointer", "KHR_audio_emitter", "KHR_audio_graph", "KHR_draco_mesh_compression", "KHR_gaussian_splatting", "KHR_gaussian_splatting_compression_spz_2", "KHR_implicit_shapes", "KHR_interactivity", "KHR_lights_punctual", "KHR_materials_anisotropy", "KHR_materials_clearcoat", "KHR_materials_diffuse_transmission", "KHR_materials_dispersion", "KHR_materials_emissive_strength", "KHR_materials_ior", "KHR_materials_iridescence", "KHR_materials_retroreflection", "KHR_materials_scatter", "KHR_materials_sheen", "KHR_materials_specular", "KHR_materials_transmission", "KHR_materials_unlit", "KHR_materials_variants", "KHR_materials_volume", "KHR_mesh_quantization", "KHR_meshopt_compression", "KHR_node_hoverability", "KHR_node_selectability", "KHR_node_visibility", "KHR_physics_rigid_bodies", "KHR_texture_basisu", "KHR_texture_procedurals", "KHR_texture_transform", "KHR_texture_video", "KHR_xmp_json_ld", "MSFT_lod"};

    // What `loadResources` leaves in the files of a package, for textures, meshes and clouds of points that stream: the KTX2 images, whose `GltfImage3D::place` then tells where they lie, the meshes of the finer levels of detail that nothing else draws, whose `GltfMesh3D::source` then reads them, and the points with an octree, whose `GltfMesh3D::Primitive::PointOctree::source` then reads them.
    struct InPlace {
        bool images = false;
        bool meshes = false;
        bool points = false;
    };

    // What an accessor without bytes holds while the reader checks the data of a file that uses an added extension: the zeros of glTF, or values that the caller reads from the extension itself afterwards, which it then hands to an `ExtensionDocument3D` and checks there.
    enum class Empty : std::uint8_t {
        Zeros,
        Awaited,
    };

    [[nodiscard]] static GltfReader3D open(const io::Package& package, std::string_view path, GltfLimits3D limits = {}, std::shared_ptr<const ExtensionSet3D> extensions = {});

    // Opens a file through a reader of it, whose buffers and images in files beside it the package holds.
    [[nodiscard]] static GltfReader3D open(const io::Package& package, std::string_view path, std::shared_ptr<io::PackageReader> source, GltfLimits3D limits = {}, std::shared_ptr<const ExtensionSet3D> extensions = {});

    // Opens bytes in memory, which stay alive and unchanged until `loadResources` returns, so the binary chunk of a GLB file is copied once, into its buffer.
    [[nodiscard]] static GltfReader3D open(std::span<const std::uint8_t> bytes, std::string_view name, GltfLimits3D limits = {}, std::shared_ptr<const ExtensionSet3D> extensions = {});

    // Opens the bytes of a file of a package that the caller read already, whose buffers and images in files beside it the package holds.
    [[nodiscard]] static GltfReader3D open(const io::Package& package, std::string_view path, std::span<const std::uint8_t> bytes, GltfLimits3D limits = {}, std::shared_ptr<const ExtensionSet3D> extensions = {});

    // Runs every step of reading at once.
    [[nodiscard]] static GltfDocument3D read(const io::Package& package, std::string_view path, GltfLimits3D limits = {}, std::shared_ptr<const ExtensionSet3D> extensions = {});
    [[nodiscard]] static GltfDocument3D read(std::span<const std::uint8_t> bytes, std::string_view name, GltfLimits3D limits = {}, std::shared_ptr<const ExtensionSet3D> extensions = {});
    [[nodiscard]] static GltfDocument3D read(const io::Package& package, std::string_view path, std::span<const std::uint8_t> bytes, GltfLimits3D limits = {}, std::shared_ptr<const ExtensionSet3D> extensions = {});

    GltfReader3D(GltfReader3D&&) noexcept;
    GltfReader3D& operator=(GltfReader3D&&) noexcept;
    GltfReader3D(const GltfReader3D&) = delete;
    GltfReader3D& operator=(const GltfReader3D&) = delete;
    ~GltfReader3D();

    // The paths in the content folder of the package of the files beside the document that its buffers, images, videos, light profiles, sounds and materials name, each once.
    [[nodiscard]] std::vector<std::string> getExternalFiles() const;

    void loadResources();
    void loadResources(InPlace left);
    [[nodiscard]] GltfDocument3D finish(Empty empty = Empty::Zeros);

  private:
    // The first bytes of a KTX2 file.
    static constexpr std::string_view kKtxSignature{"\xABKTX 20\xBB\r\n\x1A\n"};

    GltfReader3D(const io::Package* source, GltfLimits3D value, std::shared_ptr<const ExtensionSet3D> added);
    [[nodiscard]] static GltfReader3D openBytes(const io::Package* package, std::span<const std::uint8_t> bytes, std::string_view name, GltfLimits3D limits, std::shared_ptr<const ExtensionSet3D> extensions);

    // Parses the JSON of the document and checks its shape and its links, for a GLB file or a text file, from a package or from memory.
    void parseDocument(std::string_view text, bool glb, bool filesAllowed);
    void loadBuffer(std::size_t index);

    // Notes where the KTX2 images of the binary chunk lie.
    void placeImages();

    // Hands the meshes and the points that stay in the file the source that reads them.
    void placeGeometry(InPlace left);

    // Reads the bytes of the buffers that the document still reads, once the images, the meshes and the points that stay in their files let go of theirs.
    void loadBufferRanges();

    // The file that holds the bytes of a buffer, or none for a buffer of a `data:` URI and for one that compressed streams decode into, and where they start in it.
    [[nodiscard]] std::shared_ptr<io::PackageReader> openBuffer(std::size_t index) const;
    [[nodiscard]] std::uint64_t getBufferOffset(std::size_t index) const noexcept;
    void loadImageFile(GltfImage3D& image, const std::string& owner, bool left);
    void loadImage(GltfImage3D& image, std::size_t index, bool left);
    void loadAudioClip(GltfAudioClip3D& clip, std::size_t index);
    void loadVideo(GltfVideo3D& video, std::size_t index);
    void loadLightProfile(GltfLightProfile3D& profile, std::size_t index);
    void loadShader(GltfMaterial3D::Shader& shader, std::size_t material);

    // Fails for a file beside the document that the package lacks.
    void requireFile(const std::string& path, const std::string& owner) const;

    // Opens a file beside the document that holds the bytes that a buffer needs, or 0 for a file of any size.
    [[nodiscard]] std::shared_ptr<io::PackageReader> openFile(const std::string& path, const std::string& owner, std::uint64_t needed) const;
    // Opens a file beside the document within the limit of its kind, which the message of a larger file names, and within what the limits leave to every file.
    [[nodiscard]] std::shared_ptr<io::PackageReader> openWhole(const std::string& path, const std::string& owner, std::string_view limit, std::uint64_t maxBytes);
    // Reads the whole file that `openWhole` opens.
    [[nodiscard]] std::vector<std::uint8_t> readFile(const std::string& path, const std::string& owner, std::string_view limit, std::uint64_t maxBytes);

    // The media type that the signature of encoded image bytes tells, or nothing for a format that the core and the extensions the reader knows do not define.
    [[nodiscard]] static std::string_view detectMimeType(std::span<const std::uint8_t> bytes) noexcept;
    [[nodiscard]] static bool holds(std::span<const std::uint8_t> bytes, std::size_t offset, std::string_view text) noexcept;

    // Tells whether the file uses an extension that the code of the caller reads, and whether one of them has a reader.
    [[nodiscard]] bool usesAdded() const noexcept;
    [[nodiscard]] bool hasReaders() const noexcept;

    // Notes the accessors that the file gives no bytes, and refuses a file that requires an extension whose data the caller reads later while one of them still waits.
    void noteAwaited();
    void checkAwaited(const Diagnostics3D& diagnostics) const;

    const io::Package* package;
    GltfLimits3D limits;
    std::shared_ptr<const ExtensionSet3D> extensions;
    GltfDocument3D document;
    std::vector<std::size_t> awaited;

    // Where the binary chunk of a GLB file lies in the file of a package or in the bytes in memory.
    std::shared_ptr<io::PackageReader> file;
    std::span<const std::uint8_t> memory;
    std::uint64_t binaryOffset = 0;
    std::uint64_t binaryLength = 0;

    // The bytes of the files beside the document that were read whole, besides its buffers.
    std::uint64_t fileBytes = 0;
    bool hasBinary = false;
    bool loaded = false;
};

} // namespace haylen::gltf
