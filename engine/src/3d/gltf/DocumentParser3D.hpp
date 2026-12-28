#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "3d/gltf/Diagnostics3D.hpp"
#include "haylen/3d/gltf/ExtensionSet3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfLimits3D.hpp"
#include "haylen/3d/gltf/GltfReadError3D.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// Turns the JSON of a glTF file into a document and checks every rule that one object of the file obeys on its own: the keys it needs, the types, ranges and enums of its values, the indices it names, which must point at objects of the file, the extensions it uses, which the file must declare, and the URIs of its resources. The rules between objects belong to `LinkValidator3D`.
class DocumentParser3D final {
  public:
    // What the container tells about the document: whether it came in a GLB file, how long its binary chunk is, the folder of the file in the content folder and whether its resources may lie in files beside it, with the extensions that the code of the caller reads, which a file may require.
    struct Source {
        bool glb = false;
        std::optional<std::uint64_t> binaryLength;
        std::string directory;
        bool filesAllowed = true;
        const ExtensionSet3D* extensions = nullptr;
    };

    [[nodiscard]] static GltfDocument3D parse(const core::Json& root, const Source& source, const GltfLimits3D& limits, const Diagnostics3D& diagnostics);

  private:
    // The names of the extensions of a list of the file, which every object that uses one looks up.
    using Names = std::set<std::string, std::less<>>;

    // The counts of the lists of the document, which the indices of every object are checked against before the lists are read.
    struct Counts {
        std::size_t accessors = 0;
        std::size_t animations = 0;
        std::size_t audioClips = 0;
        std::size_t audioEmitters = 0;
        std::size_t audioSources = 0;
        std::size_t buffers = 0;
        std::size_t bufferViews = 0;
        std::size_t cameras = 0;
        std::size_t lights = 0;
        std::size_t lightProfiles = 0;
        std::size_t images = 0;
        std::size_t materials = 0;
        std::size_t meshes = 0;
        std::size_t nodes = 0;
        std::size_t samplers = 0;
        std::size_t scenes = 0;
        std::size_t skins = 0;
        std::size_t textures = 0;
        std::size_t variants = 0;
        std::size_t videos = 0;
        std::size_t xmpPackets = 0;
    };

    DocumentParser3D(const core::Json& documentRoot, const Source& documentSource, const GltfLimits3D& readerLimits, const Diagnostics3D& documentDiagnostics);

    void readAsset();
    void readExtensionLists();
    void readBuffers();
    void readBufferViews();
    void readAccessors();
    void readImages();

    // Reads the videos of `KHR_texture_video`, and the video that a texture plays in place of its image.
    void readVideos();
    [[nodiscard]] std::optional<GltfTexture3D::VideoSource> readVideoSource(const core::Json& extensions, const std::string& owner) const;

    // Reads the sounds, the sources and the emitters of `KHR_audio_emitter`, and the graphs of `KHR_audio_graph` between them.
    void readAudioClips(const core::Json& extension, const std::string& holder);
    void readAudioSources(const core::Json& extension, const std::string& holder);
    void readAudioEmitters(const core::Json& extension, const std::string& holder);
    [[nodiscard]] GltfAudioEmitter3D::Positional readPositional(const core::Json& object, const std::string& owner) const;
    void readAudioGraphs();

    // Gives an image, a video, a sound or a light profile the place of its bytes, exactly one of a buffer view, a file beside the document and a `data:` URI, and returns the media type that the file names for it, or an empty text. A media type that disagrees with the one of the `data:` URI is `mismatch`.
    template <typename Item> [[nodiscard]] std::string readStorage(Item& item, const core::Json& object, const std::string& owner, const std::string& kind, GltfReadError3D::Problem mismatch) const;
    void readSamplers();
    void readTextures();
    void readMaterials();
    void readMeshes();
    void readNodes();
    void readSkins();
    void readCameras();
    void readLights();

    // Reads the image-based lights of `EXT_lights_image_based`, whose faces must name images of the document.
    void readImageLights();

    // Reads the light profiles of `EXT_lights_ies`, each the text of an IES file in a buffer view, a file beside the document or a `data:` URI.
    void readLightProfiles();
    void readVariants();
    void readBehaviors();
    void readXmpPackets();

    // Checks the packet of metadata that the extensions of an object name, which must be a packet of the document.
    void checkXmpPacket(const core::Json& extensions, const std::string& owner) const;

    // Reads the flag of an extension of a node, such as `visible` of `KHR_node_visibility`, which is true without the extension or the key.
    [[nodiscard]] bool readNodeFlag(const core::Json& extensions, std::string_view extension, std::string_view key, const std::string& owner) const;

    [[nodiscard]] std::optional<GltfNode3D::LightProbes> readLightProbes(const core::Json& extensions, const std::string& nodeOwner);
    [[nodiscard]] std::optional<GltfNode3D::ReflectionProbe> readReflectionProbe(const core::Json& extensions, const std::string& nodeOwner);
    [[nodiscard]] math::Vec3 readBox(const core::Json& object, const std::string& owner);

    // The side in pixels of the faces of a cube of light, a power of two, and the images of its faces.
    [[nodiscard]] int readFaceSize(const core::Json& object, std::string_view key, const std::string& owner) const;
    [[nodiscard]] std::array<std::size_t, 6> readFaces(const core::Json& list, std::string_view key, const std::string& owner) const;

    // Reads the lower levels of detail that `MSFT_lod` on an object names, each an object of the same list other than the object itself, or none without the extension.
    [[nodiscard]] std::vector<std::size_t> readLevels(const core::Json& extensions, const std::string& owner, std::size_t self, std::size_t count, std::string_view kind);

    // Reads the shares of the screen of `MSFT_screencoverage` in the extras of a node with levels of detail: the share below which each level but the lowest gives way to the next, from the highest, and one more below which the lowest gives way to nothing, each below 1 and below the one before it, down to 0 for a level that never gives way. The extension calls the shares a hint, so shares of another count or order stay out as a whole, as if the file held none, and the log says so.
    [[nodiscard]] std::vector<float> readCoverages(const GltfNode3D& node, const std::string& owner);
    [[nodiscard]] std::vector<float> readLodErrors(const GltfNode3D& node, const std::string& owner);

    // The object of an extension of the document itself, such as its lights or the variants of its materials, or null when the document lacks it.
    [[nodiscard]] const core::Json* findDocumentExtension(std::string_view name) const;
    void readAnimations();
    void readScenes();

    // Tells whether a buffer is a fallback buffer of the compressed streams of `EXT_meshopt_compression` or `KHR_meshopt_compression`.
    [[nodiscard]] bool isFallback(const core::Json& extensions, const std::string& owner) const;
    [[nodiscard]] std::optional<GltfBufferView3D::Compression> readCompression(const core::Json& extensions, const std::string& owner) const;
    [[nodiscard]] std::optional<GltfMesh3D::Primitive::Draco> readDraco(const GltfMesh3D::Primitive& primitive, const std::string& owner) const;
    [[nodiscard]] std::vector<GltfMesh3D::Primitive::VariantMaterial> readVariantMaterials(const GltfMesh3D::Primitive& primitive, const std::string& owner);
    [[nodiscard]] std::optional<GltfMesh3D::Primitive::GaussianSplatting> readGaussianSplatting(const GltfMesh3D::Primitive& primitive, const std::string& owner) const;
    [[nodiscard]] std::optional<GltfMesh3D::Primitive::PointOctree> readPointOctree(const GltfMesh3D::Primitive& primitive, const std::string& owner);
    [[nodiscard]] int readSplatDegree(const GltfMesh3D::Primitive& primitive, bool compressed, const std::string& owner) const;
    // Returns the object of an extension among the extensions of an object, or null when the object lacks it.
    [[nodiscard]] const core::Json* findExtension(const core::Json& extensions, std::string_view name, const std::string& owner) const;
    [[nodiscard]] GltfAccessor3D::Sparse readSparse(const core::Json& object, const std::string& owner);
    [[nodiscard]] std::optional<GltfMaterial3D::TextureInfo> readTextureInfo(const core::Json& object, std::string_view key, const std::string& owner);
    [[nodiscard]] std::optional<GltfMaterial3D::TextureTransform> readTextureTransform(const core::Json& extensions, const std::string& owner);
    void readMaterialLayers(GltfMaterial3D& material, const std::string& owner);
    [[nodiscard]] GltfMaterial3D::Shader readMaterialShader(const core::Json& object, const std::string& owner);
    [[nodiscard]] float readShare(const core::Json& object, std::string_view key, const std::string& owner, float fallback) const;
    [[nodiscard]] math::Vec3 readColor(const core::Json& object, std::string_view key, const std::string& owner, math::Vec3 fallback, bool unit);
    [[nodiscard]] math::Vec2 readPair(const core::Json& object, std::string_view key, const std::string& owner, math::Vec2 fallback);
    [[nodiscard]] GltfMesh3D::Primitive readPrimitive(const core::Json& object, const std::string& owner);
    [[nodiscard]] std::vector<GltfMesh3D::Attribute> readAttributes(const core::Json& object, const std::string& owner);
    void readNodeTransform(const core::Json& object, const std::string& owner, GltfNode3D& node);

    // Reads the unit quaternion of the key `rotation` of an object, or no rotation without it.
    [[nodiscard]] math::Quat readRotation(const core::Json& object, const std::string& owner);
    [[nodiscard]] GltfAnimation3D readAnimation(const core::Json& object, const std::string& owner);
    [[nodiscard]] std::string readPointer(const GltfAnimation3D::Channel& channel, const std::string& owner);

    // Returns the objects of a list of an object, which must be a non-empty array of objects when the object has it or the list is required, and counts them against the limit of objects.
    [[nodiscard]] std::vector<const core::Json*> readList(const core::Json& owner, std::string_view key, std::string_view itemKind, const std::string& ownerName, bool required);
    void countObjects(std::size_t count);

    [[nodiscard]] const core::Json* find(const core::Json& object, std::string_view key) const;
    [[nodiscard]] const core::Json& require(const core::Json& object, std::string_view key, const std::string& owner) const;
    [[nodiscard]] const core::Json* findObject(const core::Json& object, std::string_view key, const std::string& owner) const;
    [[nodiscard]] std::string readString(const core::Json& object, std::string_view key, const std::string& owner) const;
    [[nodiscard]] std::optional<std::string> readOptionalString(const core::Json& object, std::string_view key, const std::string& owner) const;
    [[nodiscard]] bool readBool(const core::Json& object, std::string_view key, const std::string& owner) const;
    [[nodiscard]] std::uint64_t readInteger(const core::Json& value, std::string_view key, const std::string& owner, std::uint64_t minimum, std::uint64_t maximum) const;
    [[nodiscard]] std::optional<std::uint64_t> readOptionalInteger(const core::Json& object, std::string_view key, const std::string& owner, std::uint64_t minimum, std::uint64_t maximum) const;
    [[nodiscard]] std::size_t readIndex(const core::Json& object, std::string_view key, const std::string& owner, std::size_t count, std::string_view kind) const;
    void requireIndex(std::uint64_t index, std::string_view key, const std::string& owner, std::size_t count, std::string_view kind) const;
    [[nodiscard]] std::optional<std::size_t> readOptionalIndex(const core::Json& object, std::string_view key, const std::string& owner, std::size_t count, std::string_view kind) const;
    [[nodiscard]] std::vector<std::size_t> readIndices(const core::Json& object, std::string_view key, const std::string& owner, std::size_t count, std::string_view kind);
    [[nodiscard]] double readNumber(const core::Json& value, std::string_view key, const std::string& owner) const;
    [[nodiscard]] float readFloat(const core::Json& value, std::string_view key, const std::string& owner) const;
    [[nodiscard]] std::optional<float> readOptionalFloat(const core::Json& object, std::string_view key, const std::string& owner) const;
    [[nodiscard]] std::vector<float> readFloats(const core::Json& object, std::string_view key, const std::string& owner, std::optional<std::size_t> size);
    [[nodiscard]] core::Json readExtras(const core::Json& object) const;
    [[nodiscard]] core::Json readExtensions(const core::Json& object, const std::string& owner) const;

    // Fails for a value outside a range that includes its ends.
    void requireRange(double value, double minimum, double maximum, std::string_view key, const std::string& owner) const;
    [[noreturn]] void wrongType(std::string_view key, const std::string& owner, std::string_view expected) const;
    [[nodiscard]] static std::string_view describeType(const core::Json& value) noexcept;
    [[nodiscard]] bool isUsed(std::string_view extension) const noexcept;
    [[nodiscard]] bool isRequired(std::string_view extension) const noexcept;

    const core::Json& root;
    const Source& source;
    const GltfLimits3D& limits;
    const Diagnostics3D& diagnostics;
    GltfDocument3D document;
    Counts counts;
    Names usedNames;
    Names requiredNames;
    std::size_t objects = 0;
};

} // namespace haylen::gltf
