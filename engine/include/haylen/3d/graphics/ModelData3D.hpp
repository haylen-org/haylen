#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/3d/animation/SkinWeights3D.hpp"
#include "haylen/3d/gltf/GltfLimits3D.hpp"
#include "haylen/3d/gltf/GltfNode3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/LineData3D.hpp"
#include "haylen/3d/graphics/MapTexture3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/3d/graphics/PointCloudData3D.hpp"
#include "haylen/3d/graphics/PointData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/SplatData3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/3d/lighting/LightProfile3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"
#include "haylen/audio/Emitter.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/Language.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/graphics/VideoFile.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::gltf {
struct GltfCamera3D;
struct GltfDocument3D;
struct GltfLight3D;
} // namespace haylen::gltf

namespace haylen::audio {
class Decoders;
struct SoundGraphSet;
} // namespace haylen::audio

namespace haylen::core {
class JobSystem;
} // namespace haylen::core

namespace haylen::graphics3d {

class MeshStream3D;
class ModelMeter3D;

// A glTF document as the data of a model on the CPU, which a worker builds and `Model3D::create` turns into meshes, textures and materials on the frame thread: the textures decoded for their samplers, the materials, the meshes, the nodes of the scene that the file shows, and the skeleton, skins and clips that move them.
class ModelData3D final {
  public:
    // How a document becomes a model: whether its meshes take the normals of `MeshData3D::makeContourNormals`, whether the meshes that `Model3D` makes of it keep their data on the CPU, whether `mergeStaticMeshes` joins those that never move, the options of `addBarycentrics` for meshes that take their coordinates, the texels along each side of one repeat of the texture coordinates that its procedural graphs paint, the most samples of anisotropic filtering of its textures whose filters are all linear and that have mipmaps, or none for the most that the device takes, the decoders that read its sounds, or none for a model without them, and the jobs whose workers share the painting of its procedural graphs, or none for the calling thread alone.
    struct Options {
        bool contours = true;
        bool keepData = false;
        bool mergeStatic = false;
        std::optional<MeshTools3D::BarycentricOptions> barycentrics{};
        int proceduralSize = 1024;
        std::optional<int> anisotropy{};
        const audio::Decoders* soundDecoders = nullptr;
        core::JobSystem* jobs = nullptr;

        // The shader language of the GPU device that draws the model, whose code is all that its shaders keep, or `None` for the code of every language.
        gpu::Language language = gpu::Language::None;

        // The most that the model may make of the file, whose parts share data of it that each of them then holds.
        gltf::GltfLimits3D limits{};
    };

    static constexpr int kMinProceduralSize = 16;
    static constexpr int kMaxProceduralSize = 2048;

    // The video of `KHR_texture_video` that a texture plays: the place of the texture in the file, the video file of the package or the bytes of the video inside the glTF file, the time in seconds that it starts at, whether it plays by itself and starts again at its end, and the picture that the texture shows until its first frame, the image of the texture or one pixel that leaves the material as it is.
    struct Video {
        std::size_t texture = 0;
        std::shared_ptr<graphics::VideoFile> file{};
        float playhead = 0.0F;
        bool autoplay = false;
        bool loop = false;
        graphics::Image poster{};
    };

    // A texture of the file prepared for its sampler and for the color space of the slots that read it, with its image or its video.
    struct Texture {
        graphics::TextureImage image{};
        std::optional<Video> video{};
        graphics::Texture::Options options{};
        std::string label{};
    };

    // The impostor that a material of the file draws: its views along each side of their square grid, whether they hold the upper half alone, the middle and the radius of the sphere of the model that it shows, and the texture of its normals and depths by its place among the textures, as `gltf::GltfMaterial3D::Impostor` describes them.
    struct Impostor {
        std::uint32_t views = 0;
        bool hemisphere = false;
        math::Vec3 center{};
        float radius = 0.0F;
        std::optional<std::size_t> normalDepthTexture{};
    };

    // The surface shader that the build compiled from the procedural graphs of a material, as `gltf::GltfMaterial3D::Shader` describes it, with the place among the textures and the transform of what it reads under each name.
    struct Surface {
        struct Texture {
            std::string name{};
            std::optional<std::size_t> texture{};
            Material3D::TextureTransform transform{};
        };

        graphics::Shader shader{};
        std::vector<Texture> textures{};
    };

    // A material of the file: its name, or `material` with its place in the file, such as `material 2`, for one without a name, its options without their textures, which leave out what a surface shader draws in their place, the texture of each slot by its place among the textures, the layers of its map texture, one for each image that its maps read, which the materials that read the same images share, or null for a material without a map, and the sets of texture coordinates of the file that the first and the second set of the meshes that draw with it hold, which are the sets 0 and 1 unless a texture reads a set past them.
    struct Material {
        std::string name{};
        Material3D::Options options{};
        std::optional<std::size_t> baseColorTexture{};
        std::optional<std::size_t> metallicRoughnessTexture{};
        std::optional<std::size_t> normalTexture{};
        std::optional<std::size_t> occlusionTexture{};
        std::optional<std::size_t> emissiveTexture{};
        std::shared_ptr<MapTexture3D::Layers> maps{};
        std::array<std::uint32_t, 2> coordinateSets{0, 1};
        std::optional<Impostor> impostor{};
        std::optional<Surface> surface{};
    };

    // A mesh of the file, every primitive of triangles a submesh of it with the material of its slot by its place among the materials, or none for the default material of glTF, and the material of each slot in each variant of the materials of the file, the joints and weights of its skin in its vertices, or in `skinWeights` with 8 influences for a mesh whose file gives its vertices more than one set of joints, the morph weights that its nodes start from and its name, with the gaussian splats of its primitives of `KHR_gaussian_splatting` in one cloud, as `GltfSplats3D` reads them. A mesh without triangles holds no positions, and one with triangles that names no submesh draws them all with its first material.
    struct Mesh {
        MeshData3D data{};
        std::optional<SplatData3D> splats{};

        // The primitives of lines and of points of the mesh in the colors of their materials, each kind joined into the data that every node of the mesh shares, or null for none.
        std::shared_ptr<const LineData3D> lines{};
        std::shared_ptr<const PointData3D> points{};

        // The points of the primitive with an octree of `HAYLEN_point_octree`, or null for none. A mesh with more of them leaves the others to meshes of their own at the end of the meshes.
        std::shared_ptr<const PointCloudData3D> cloud{};
        std::vector<std::optional<std::size_t>> materials{};
        std::vector<std::vector<std::optional<std::size_t>>> variantMaterials{};
        std::optional<animation3d::SkinWeights3D> skinWeights{};

        // The normals of `MeshData3D::makeContourNormals`, which the reader of the file makes away from the frame thread, empty for a mesh that needs none or data read without contours, or nothing for data that leaves them to the upload.
        std::optional<std::vector<math::Vec3>> contourNormals{};
        std::vector<float> weights{};
        std::string name{};

        // Where the mesh of a node takes its finer levels of detail from while it holds the lowest one alone, or null for a mesh that holds every level.
        std::shared_ptr<const MeshStream3D> stream{};
    };

    // The projection of a camera of the file, which the camera of the settings of the app takes over: a perspective with its vertical field of view, or an orthographic view with its height in meters, and the planes where it starts and ends, the far plane of a perspective without one at infinity.
    struct Camera {
        Camera3D::Projection projection = Camera3D::Projection::Perspective;
        float fieldOfView = 0.0F;
        float orthographicSize = 0.0F;
        float nearPlane = 0.0F;
        float farPlane = 0.0F;
    };

    // A scene of the file: its name and the nodes at its root.
    struct Scene {
        std::string name{};
        std::vector<std::size_t> roots{};

        // The emitters that sound everywhere while a copy shows the scene, by their places among those of the sounds.
        std::vector<std::size_t> emitters{};
    };

    // A node of the file: its name by the rule of `animation3d::GltfNodeNames3D`, which the clips of the file name it by, its parent and children, its transform relative to its parent, its mesh with the skin that bends it, which for a node with the levels of detail of `MSFT_lod` and the shares of the screen of `MSFT_screencoverage` is a mesh of its own whose levels are the meshes of those levels, the morph weights it starts from and the matrices of the copies of `EXT_mesh_gpu_instancing` in its space, which draw the mesh in place of the node itself, its camera, its light of `KHR_lights_punctual` or of `EXT_lights_ies` in the units of the render world, the baked light probes and the reflection probe of the box around it, as `HAYLEN_light_probes` and `HAYLEN_reflection_probe` give them, where the reflection probe gets its environment with the textures of the model, the emitter of `KHR_audio_emitter` that sounds from it, by its place among those of the sounds, the places of its copies in the light map of their materials as `HAYLEN_lightmap` gives them, one alone for a node without copies and none without a light map, whether it is a bone of the skeleton of the model, whether the physics of `KHR_physics_rigid_bodies` moves it with a motion of its own, whether it shows and whether a person may select it and hover over it, as the extensions of visibility, selectability and hoverability give them, and the `extras` of the file.
    struct Node {
        std::string name{};
        std::optional<std::size_t> parent{};
        std::vector<std::size_t> children{};
        math::Transform3D transform{};
        std::optional<std::size_t> mesh{};
        std::optional<std::size_t> skin{};
        std::vector<float> weights{};
        std::vector<math::Mat4> copies{};
        std::optional<Camera> camera{};
        std::optional<lighting3d::Light3D> light{};
        std::optional<lighting3d::LightProbeGrid3D> lightProbes{};
        std::optional<lighting3d::ReflectionProbe3D> reflectionProbe{};
        std::optional<std::size_t> emitter{};
        std::vector<math::Vec4> lightMapPlaces{};
        bool bone = false;
        bool simulated = false;
        bool visible = true;
        bool selectable = true;
        bool hoverable = true;
        core::Json data{};

        // Whether a copy of the model gives the node components, so a bone that holds some needs a node of its own in the tree.
        [[nodiscard]] bool holdsParts() const noexcept {
            return mesh || camera || light || lightProbes || reflectionProbe;
        }
    };

    // The image-based light of `EXT_lights_image_based` that the scene of the file shows around it, which a model gives as an environment: the faces of its sky by their places among the textures, as linear light in the order +X, -X, +Y, -Y, +Z and -Z, the nine spherical harmonics of the radiance of its ambient light, its intensity, its rotation and the side of the cube that its sky bakes into.
    struct Environment {
        std::array<std::size_t, 6> faces{};
        std::array<math::Vec3, 9> harmonics{};
        float intensity = 1.0F;
        math::Quat rotation = math::Quat::identity();
        int resolution = 256;
    };

    // What the reflection probe of a node mirrors: the node, the six faces by their places among the textures, as linear light in the order of those of an environment, the scale of their light and their side in pixels.
    struct Reflections {
        std::size_t node = 0;
        std::array<std::size_t, 6> faces{};
        float intensity = 1.0F;
        int resolution = 0;
    };

    // The sounds of `KHR_audio_emitter` and `KHR_audio_graph`, which every copy of the model plays on its own: each source of the file with its priority for the mixer, where a source without a name, or with the name of one before it, takes the name `source` with its place in the file, such as `source 2`, each emitter with its gain and, for one that sounds from a node, its cone and its falloff, the emitters of the graphs without outputs, which sound everywhere, and the sources and the graphs that feed the emitters.
    struct Sounds {
        struct Source {
            std::string name{};
            std::uint8_t priority = 0;
        };

        struct Emitter {
            float gain = 1.0F;
            std::optional<audio::Emitter> place{};
        };

        std::vector<Source> sources{};
        std::vector<Emitter> emitters{};
        std::vector<std::size_t> everywhere{};
        std::shared_ptr<const audio::SoundGraphSet> set{};
    };

    // The file that the model came from, which messages name, and the packet of metadata of `KHR_xmp_json_ld` that its asset names, such as its title, author and license, or null.
    std::string file{};
    core::Json metadata{};

    // Whether the meshes that `Model3D` makes of the data keep it on the CPU, as the option `keepData` of `Mesh3D` does.
    bool keepData = false;
    std::vector<Texture> textures{};
    std::vector<Material> materials{};
    std::vector<Mesh> meshes{};

    // The names of the variants of the materials of the file, which the extension `KHR_materials_variants` gives.
    std::vector<std::string> variants{};
    std::vector<Node> nodes{};

    // The scenes of the file, and the place among them of the one it shows: the scene the file names, or its first one. A scene without a name, or with the name of one before it, takes the name `scene` with its place in the file, such as `scene 2`, and a file without scenes gives the one scene `scene 0` of every node without a parent.
    std::vector<Scene> scenes{};
    std::size_t scene = 0;

    // The one skeleton of every skin of the file, which is null for a file without skins, the skins over it and the clips of the animations of the file, each named after its animation, or `animation` with its place in the file, such as `animation 2`, for an animation without a name or with the name of one before it.
    std::shared_ptr<const animation3d::Skeleton3D> skeleton{};
    std::vector<std::shared_ptr<const animation3d::Skin3D>> skins{};
    std::vector<std::shared_ptr<const animation3d::Clip3D>> clips{};

    // The primitives of points and lines of the file that a model does not draw: those that a skin or morph targets move, and those of the meshes that a node draws by levels of detail or as copies.
    std::size_t skippedPrimitives = 0;

    // The channels of the animations of the file that the clips do not key, as `Clip3D::keysGltfChannel` tells.
    std::size_t skippedChannels = 0;

    // The maps of the layers of the materials whose texture plays a video, which show the image of the texture, or no map for a texture without one, since the maps of a material share one texture of layers.
    std::size_t skippedVideos = 0;

    // A sentence for each procedural graph of `KHR_texture_procedurals` that no image shows, such as one that reads the position of the surface, whose textures keep the images that the file gives them, and for each one that paints with fewer texels than the options ask for.
    std::vector<std::string> proceduralNotes{};

    // The sounds of the file, or null for a file without them or data read without the decoders of sounds, with a sentence for each sound that stays silent and for each audio graph that does not play.
    std::shared_ptr<const Sounds> sounds{};
    std::vector<std::string> soundNotes{};

    // The image-based light of the scene of the file, or none.
    std::optional<Environment> environment{};

    // The baked reflections of the nodes, none for data read without images.
    std::vector<Reflections> reflections{};

    // The objects of a file with behavior graphs of `KHR_interactivity` as the file gives them, without the bytes of its buffers, its images, its sounds and its light profiles, which the pointers of its graphs name, and the names of the graphs, or null and none for a file without graphs. A graph without a name, or with the name of one before it, takes the name `graph` with its place in the file, such as `graph 1`.
    std::shared_ptr<const gltf::GltfDocument3D> objects{};
    std::vector<std::string> behaviors{};

    // Builds the model of a document by the options, decoding its images through the decoders, transcoding those of Basis Universal to the best format that the device samples and painting its procedural graphs, which takes long enough to belong on a worker. Throws `gltf::GltfReadError3D` with a sentence that names the file for what the document holds that a model cannot draw, such as a texture without an image that Haylen reads, texture coordinates past the second set or a skinned primitive without joints, `std::runtime_error` for an image that does not decode and `std::invalid_argument` for a procedural size outside `kMinProceduralSize` to `kMaxProceduralSize`.
    [[nodiscard]] static ModelData3D fromGltf(const gltf::GltfDocument3D& document, const gpu::Device::Capabilities& device, const graphics::ImageDecoders& decoders, const Options& options);

    // Builds the model without its textures, its maps, its environment and the normals of its contours, so no image of the file decodes, as tools that work on its shapes need, such as `VertexAnimationBaker3D`. Its meshes, nodes, skins and clips are those of `fromGltf`, and it throws as `fromGltf` does.
    [[nodiscard]] static ModelData3D fromGltfWithoutImages(const gltf::GltfDocument3D& document);

    // Gives every mesh of triangles the coordinates of `MeshTools3D::addBarycentrics`, which the wireframes of materials take, with its morph targets, its skin weights and the normals of its contours.
    void addBarycentrics(const MeshTools3D::BarycentricOptions& options);

    // Joins the meshes of the nodes that never move into meshes of up to 65535 vertices, one for each scene, material and set of vertex attributes, whose parts lie near each other, so a scene of many small meshes draws in few draws that the culling still skips one by one. Each joined mesh draws at a node of its own at the root of its scene, named `merged` with its place, such as `merged 0`, and the nodes that it drew for keep everything but their meshes. A mesh stays with its node when something may move, hide or pick it apart from the others, or when it draws in a way of its own: under a node that a clip moves, that physics moves, that is a bone, that is hidden or that `KHR_node_selectability` or `KHR_node_hoverability` leaves out, with a skin, morph targets, levels of detail, copies, lines, points or gaussian splats, with a material that blends or lets light through, with materials that the variants of the file change, in a node that several scenes show, for a mesh that several nodes draw, which already share one draw, and for one whose materials no other mesh shares. A model with behavior graphs keeps every mesh, since its graphs name them.
    void mergeStaticMeshes();

    // The projection of a camera of a file, a light of `KHR_lights_punctual` and the light of a profile that a node places by `EXT_lights_ies`, as the nodes of a model take them.
    [[nodiscard]] static Camera readCamera(const gltf::GltfCamera3D& camera);
    [[nodiscard]] static lighting3d::Light3D readLight(const gltf::GltfLight3D& light);
    [[nodiscard]] static lighting3d::Light3D readProfileLight(const gltf::GltfNode3D::ProfileLight& source, const lighting3d::LightProfile3D& profile);
    [[nodiscard]] static lighting3d::Light3D::ShadowMask readShadowMask(const gltf::GltfNode3D& node) noexcept;

  private:
    friend class MeshStream3D;

    // A light of the file without a range reaches as far as it lights a surface that faces it with this illuminance, in lux, the light of a dim night.
    static constexpr float kLightReachIlluminance = 0.01F;

    void setAnisotropy(int anisotropy, int most);

    // Reads everything but the materials, where a mesh whose finer levels stay in the file reads them later as the options and the device read the first ones.
    void readShapes(const gltf::GltfDocument3D& document, const Options& options, const gpu::Device::Capabilities* device);
    void readNodes(const gltf::GltfDocument3D& document, ModelMeter3D& meter);
    [[nodiscard]] static bool isSimulated(const gltf::GltfNode3D& node);
    [[nodiscard]] static std::vector<math::Vec4> readLightMapPlaces(const gltf::GltfDocument3D& document, const gltf::GltfNode3D& node);
    [[nodiscard]] static std::vector<math::Mat4> readCopies(const gltf::GltfDocument3D& document, std::size_t node);
    void readProfileLights(const gltf::GltfDocument3D& document);
    [[nodiscard]] static lighting3d::LightProfile3D readProfile(const gltf::GltfDocument3D& document, std::size_t profile);
    void readSkins(const gltf::GltfDocument3D& document, ModelMeter3D& meter);

    // Returns the clouds of points of each mesh past the first one, which its mesh holds.
    [[nodiscard]] std::vector<std::vector<std::shared_ptr<const PointCloudData3D>>> readMeshes(const gltf::GltfDocument3D& document, const std::vector<bool>& leveled, ModelMeter3D& meter);
    std::vector<bool> readLevels(const gltf::GltfDocument3D& document, const std::vector<bool>& leveled, const Options& options, const gpu::Device::Capabilities* device, ModelMeter3D& meter);
    void countHiddenStrokes(const gltf::GltfDocument3D& document, const std::vector<bool>& leveled);
    void dropLevelMeshes(const std::vector<bool>& leveled, const std::vector<bool>& drawn, std::vector<std::vector<std::shared_ptr<const PointCloudData3D>>>& clouds);

    // Returns the nodes that draw each mesh.
    [[nodiscard]] std::vector<std::vector<std::size_t>> listUsers() const;
    void splitSplats(std::span<const std::vector<std::size_t>> users, const ModelMeter3D& meter);
    void splitClouds(std::span<const std::vector<std::size_t>> users, std::span<const std::vector<std::shared_ptr<const PointCloudData3D>>> clouds, const ModelMeter3D& meter);

    // Adds a mesh at the end of the meshes, which a node of its own under each of the nodes of another mesh draws, named after that node with the end.
    void addMeshBeside(std::span<const std::size_t> users, Mesh added, std::string_view end, const ModelMeter3D& meter);
    [[nodiscard]] static std::size_t findLevelMesh(const gltf::GltfDocument3D& document, std::size_t node, std::size_t level);
    void readClips(const gltf::GltfDocument3D& document, ModelMeter3D& meter);
    void readScenes(const gltf::GltfDocument3D& document);
    void readBehaviors(const gltf::GltfDocument3D& document);
    static void makeContourNormals(Mesh& mesh, bool contours);
    static void addBarycentrics(Mesh& mesh, const MeshTools3D::BarycentricOptions& options);
};

} // namespace haylen::graphics3d
