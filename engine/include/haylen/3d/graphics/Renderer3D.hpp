#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Antialiasing3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Capabilities3D.hpp"
#include "haylen/3d/graphics/DebugDraw3D.hpp"
#include "haylen/3d/graphics/DebugView3D.hpp"
#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/3d/graphics/DepthConvention3D.hpp"
#include "haylen/3d/graphics/Impostor3D.hpp"
#include "haylen/3d/graphics/LightmapBake3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Parameters3D.hpp"
#include "haylen/3d/graphics/PathTracing3D.hpp"
#include "haylen/3d/graphics/PostEffect3D.hpp"
#include "haylen/3d/graphics/Quality3D.hpp"
#include "haylen/3d/graphics/QualityAdaptation3D.hpp"
#include "haylen/3d/graphics/RenderSettings3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/SceneTransition3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/Tier3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/TransitionEffect.hpp"
#include "haylen/debug/DrawingsClient.hpp"
#include "haylen/debug/Picking.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/FrameSource.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/platform/ThermalState.hpp"

namespace haylen::core {
class JobSystem;
} // namespace haylen::core

namespace haylen::graphics {
class Device;
class FrameComposer;
class FrameTarget;
struct FramePass;
} // namespace haylen::graphics

namespace haylen::xr {
class Session;
} // namespace haylen::xr

namespace haylen::graphics3d {

class Anchor3D;
class ViewCells3D;

// Draws render worlds through cameras into views, which reach the frame as entries of the frame composer of the engine, ordered with the canvases of 2D and the entries of every other renderer. A view draws its world as the world is when the frame ends: it skips the instances that its camera cannot see, takes the lights that reach what it sees, draws the shadows of the lights that cast them into tiles of one shadow atlas, which keeps the tiles of spot and point lights from frame to frame while nothing they show changes, sorts the opaque and masked surfaces from front to back by pipeline, material and mesh and draws the instances that share a submesh, a mesh and a material in one instanced draw, sorts the blended ones from back to front, and draws them lit in linear light with depth into an image of its own, after the effects of the screen that its camera names ran on its surfaces and wrote the light of its screen, with several samples in each pixel that resolve into one after the view, weighted by their brightness where the device reads them one by one, smooths the edges of its light with the antialiasing that its camera names, runs the effects of the lens that its camera names on it, and then covers its area of the destination in the output color space of its camera through the tone mapping that its camera names. The renderer keeps the data of every instance of a world on the GPU and sends only what changed. A frame that draws what the frame before it drew allocates nothing. Every method runs on the frame thread. The built-in plugin `haylen.graphics3d` runs the renderer of an engine and provides it as the source-only service `haylen.graphics3d.Renderer3D`, which C++ code finds with `engine.getService<graphics3d::Renderer3D>()`.
class Renderer3D final : public graphics::FrameSource {
  public:
    static constexpr std::string_view kService = "haylen.graphics3d.Renderer3D";

    // The camera that the person sees a world through, as the last frame drew it: its place and turn in the world, whether its projection is orthographic, the half width and half height of the view, in meters for an orthographic one and as the tangents of its angles for the others, and its planes.
    struct ActiveView {
        math::Vec3 position{};
        math::Quat rotation{};
        bool orthographic = false;
        math::Vec2 reach{1.0F, 1.0F};
        float nearPlane = 0.0F;
        float farPlane = 0.0F;
    };

    // Views reach their destination by order, lowest first, and views and canvases with the same order in the order they began.
    struct ViewOptions {
        int order = 0;

        // The material whose surfaces the view leaves out, such as the one of a mirror in the view that draws what the mirror shows.
        std::optional<Material3D> without{};

        // Whether the view draws an image that surfaces of the world read, such as what a mirror shows, so no debug view takes its place and the parts of the world, such as a water whose wakes follow the camera, take no notice of it.
        bool feedsWorld = false;
    };

    // What the last frame drew: its views, those of them that held still since the frame before, whose camera, instances, lights, meshes, materials and textures stayed the same, and those of them that settled, which hold still and draw without jitter the image that their effects and antialiasing gathered, so the next frame draws the same image while nothing changes but the exposure that a camera adapts, the passes and draw calls of the views, of their G-buffers and of their images on their destinations, the triangles that their meshes sent to the GPU in every pass, once for each instance and before the GPU culled any copy, the effects that the views ran, the instances drawn, those that the cameras could not see, those past their draw distances, those that occluders hid and those drawn at a coarser level of detail, the lights that the views took and those they cut past the light budget, the decals and the reflection probes alike, the faces of the captures of reflection probes that drew, the instances that the shadow maps drew, once for each map that drew them, the tiles of the shadow atlas they drew and those of spot and point lights that the atlas kept from the frame before without a draw, the changes of pipeline between draws, the draws skipped while their pipelines compiled, the bytes of the instances and of the lights sent to the GPU, and the views of two eyes that drew both eyes in one pass of two views.
    struct Stats {
        std::size_t views = 0;
        std::size_t stillViews = 0;
        std::size_t settledViews = 0;
        std::size_t passes = 0;
        std::size_t drawCalls = 0;
        std::size_t triangles = 0;
        std::size_t effects = 0;
        std::size_t instances = 0;
        std::size_t culled = 0;
        std::size_t distanceCulled = 0;
        std::size_t occlusionCulled = 0;
        std::size_t testedCopies = 0;
        std::size_t lodDraws = 0;
        std::size_t lights = 0;
        std::size_t lightsCut = 0;
        std::size_t decals = 0;
        std::size_t decalsCut = 0;
        std::size_t reflectionProbes = 0;
        std::size_t reflectionProbesCut = 0;
        std::size_t reflectionProbeFaces = 0;
        std::size_t lightProbeGrids = 0;
        std::size_t lightProbeGridsCut = 0;
        std::size_t lightProbeFaces = 0;
        std::size_t lightProbeRays = 0;
        std::size_t fogVolumes = 0;
        std::size_t fogVolumesCut = 0;
        std::size_t shadowCasters = 0;
        std::size_t shadowTiles = 0;
        std::size_t shadowTilesCached = 0;
        std::size_t pipelineChanges = 0;
        std::size_t waitingDraws = 0;
        std::size_t uploadedBytes = 0;
        std::size_t stereoViews = 0;
    };

    // The estimated bytes of GPU memory that the textures, the render targets and the meshes of the process take, with the buffers of the mesh pools whole.
    struct Memory {
        std::size_t textures = 0;
        std::size_t targets = 0;
        std::size_t meshes = 0;
    };

    // The record of one instance that its programs read from the vertex stream of the instances of its world, or of one copy of a batch from the stream of its batch, which steps once for each instance: the three rows of its world matrix, its tint in linear light, the three rows of its world matrix in the frame before, which the motion of the G-buffer reads, its custom data, which the vertex stage of a surface or raw shader reads, the texel of the directory of its joint palette and morph weights, which a skinned or morphed mesh reads, the first texel and the count of its attributes, which a surface or raw shader reads, and its identity, which the G-buffer keeps.
    static constexpr std::size_t kInstanceRecordSize = 144;

    // The record of each volume of fog of a view, eight rows of four numbers.
    static constexpr std::size_t kFogVolumeRecordSize = 8 * 16;

    // The header of the lights of one view that its programs read, which the GPU takes again only in a frame that changes it: the camera, the counts, the depth, the distance of a fragment of logarithmic depth, the settings of the clusters, the shares of the light of the screen, the settings and the turn of the environment and the nine spherical harmonics of its ambient light in twenty rows of four numbers, then its fog with its grid, the start of the view and its air, and the records of its volumes of fog.
    static constexpr std::size_t kLightsBlockSize = 38 * 16 + RenderWorld3D::kMaxViewFogVolumes * kFogVolumeRecordSize;

    // The record of each light that the view takes, four rows of four numbers, which the GPU takes again with the header.
    static constexpr std::size_t kLightRecordSize = 4 * 16;

    Renderer3D();
    ~Renderer3D() override;

    Renderer3D(const Renderer3D&) = delete;
    Renderer3D& operator=(const Renderer3D&) = delete;

    // Makes the GPU objects and the built-in effects of the renderer on the device, and drops them again, which its plugin does as it starts and stops. A renderer draws only while it runs, so the calls that draw, capture or add to it throw `std::logic_error` before it starts and after it stops. Throws `std::logic_error` when the renderer already runs, and `std::invalid_argument` for a light budget or a size of the decal textures outside its range and for a quality that `Quality3D::check` refuses.
    // The light budget is the most lights that light the surfaces of one view, from 1 to `RenderSettings3D::kMaxLights`, of which a surface reads every light without a position and only the lights with one whose spheres reach the cluster of the view it lies in. The clusters list each light in 16 bits, and a view whose lights each reach every cluster still lists them in the 2048 rows of a data image that every device holds. The textures of the decals of a view lie in one texture array whose layers are `RenderSettings3D::decalTextureSize` pixels on a side, a power of 2.
    void start(graphics::Device& device, core::JobSystem& jobs, graphics::FrameComposer& composer, const Shaders3D& shaders, const RenderSettings3D& settings);
    void stop() noexcept;
    [[nodiscard]] bool isRunning() const noexcept;

    // Draws the world through the camera into a view of the destination that the frame sends its entries to, the screen or the capture that is open, covering the viewport of the camera, or into a view for each eye of a stereo camera, laid out on the viewport by the layout of its stereo. A viewport that reaches past the destination keeps its projection and draws only the part inside the destination, and a view that lies wholly outside it draws nothing, as does a view of a frame in which the shader packages of 3D still read, which `isReadingShaders` tells, or that skipped a draw whose pipeline the device still compiles, which `isCompilingPipelines` tells. A view into a render target that keeps a depth attachment writes the depth of its opaque and masked surfaces there too, through the projection of its camera, which the first view of the frame into the target clears and where the nearest surface of the views that cover a pixel stays. Throws `std::logic_error` outside the drawing of a frame, and `std::invalid_argument` without a world, for a camera whose fields cannot draw, whose samples the device does not draw with the formats of the views, that names an effect that no connected effect holds, an antialiasing that no connected antialiasing holds, an effect of the lens that no connected one holds or a tone mapping that no connected tone mapping holds or whose connection is blocked, and for a camera with effects on a device that samples no depth image of the format of the views.
    void render(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, const ViewOptions& options);
    void render(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera);

    // Looks for the cells of the image whose instances, surfaces or light changed since they drew, and draws the world through the camera into the cells that `ViewCells3D::collectChanged` found then, each inside its own area, while the other cells keep their pictures. The view covers the area, in pixels of the image, which takes in every changed cell, draws before every view of the frame and is false while the shader packages of 3D still read. Clouds of splats and outlines show in no cell, and a transmissive surface shows no light behind it, since each of them reads the pixels around it. `renderCells` throws `std::invalid_argument` for a camera that does not clear to a color or that takes effects, a named antialiasing, automatic exposure, stereo, a resolution scale, a render height or the scale of the adaptive quality, and `std::logic_error` outside the drawing of a frame.
    void findChangedCells(const RenderWorld3D& world, ViewCells3D& cells);
    bool renderCells(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, const std::shared_ptr<ViewCells3D>& cells, const math::Rect2D& area);

    // The most subcameras that one group camera draws.
    static constexpr std::size_t kMaxSubcameras = 16;

    // Draws the world through each subcamera into a view of the destination that covers the viewport of that subcamera, as `render` does, while the views share one preparation of the world through the group camera: the views cull the instances that the group camera cannot see, take the levels of detail and the layers that it sees, skip the instances that the occluders hide from every subcamera, take the lights that reach its sight, ranked from its position, and read the shadows planned for it, which draw once for every view, and draw their surfaces in the order of their distance from it. Each subcamera keeps its own position, projection, viewport, settings of its image, effects and tone mapping, and lights its surfaces from its own eye. The group camera spans what every subcamera sees, such as a camera between the eyes of a headset with a field of view that holds both, or a camera that holds the panes of a wall of screens. Throws as `render` does, and `std::invalid_argument` for no subcamera or more than `kMaxSubcameras`, a missing subcamera, or a group camera or a subcamera with stereo.
    void renderGroup(std::shared_ptr<RenderWorld3D> world, const Camera3D& group, std::span<const Camera3D* const> subcameras, const ViewOptions& options);
    void renderGroup(std::shared_ptr<RenderWorld3D> world, const Camera3D& group, std::span<const Camera3D* const> subcameras);

    // The order of the views of a session among the entries of their images, whether the first view of the session also draws into the destination that the frame sends its entries to, such as the window of a desktop that shows what the person in the headset sees, whether each view whose runtime publishes the image of its camera, such as a phone in augmented reality, shows that image behind the world in place of what its camera clears to, and whether the views take the ambient light of the room that the runtime estimates in place of the ambient light of the environment of the camera or the world, which keeps its sky for the reflections and the background.
    struct SessionOptions {
        int order = 0;
        bool mirror = false;
        bool cameraImage = true;
        bool lightEstimate = true;
        bool depthOcclusion = true;
    };

    // Draws the world through every view of the frame of an XR session into the image of that view, which the runtime owns and shows, with the depth of the views where the runtime takes it for its reprojection. The camera places the space of the session in the world through its position and rotation, so every view looks from the camera turned and moved by the pose of the view, and gives every view its settings, effects and tone mapping, while each view takes the field of view of its eye. The views share one preparation of the world through a group camera that spans every eye, as `renderGroup` does, for each image that they share, and draw nothing in a frame that the person does not see. A mirror draws the first view again into the viewport of the camera in the destination of the frame, with the vertical field of view of that eye. Throws as `renderGroup` does, and `std::invalid_argument` for a session whose images belong to another graphics API than the device, or that the device does not draw into.
    void renderSession(std::shared_ptr<RenderWorld3D> world, const xr::Session& session, const Camera3D& camera, const SessionOptions& options);
    void renderSession(std::shared_ptr<RenderWorld3D> world, const xr::Session& session, const Camera3D& camera);

    // A frame of a scene transition of 3D: its kind, the images of the change, the eased progress from 0 to 1 and the color of its edge.
    struct Transition {
        SceneTransition3D::Kind kind = SceneTransition3D::Kind::DepthBlend;
        core::TransitionEffect::Frames frames{};
        float progress = 0.0F;
        math::Color color = math::Color::black();
    };

    // Draws a frame of the transition over the destination that the frame sends its entries to, after the entries before it. Each image takes the distance of its surfaces from the depth that the last 3D view of the frame that drew into it wrote, through the projection of that view, and an image that no 3D view filled lies beyond every surface. Throws `std::logic_error` outside the drawing of a frame.
    void drawTransition(const Transition& transition);

    // The size in pixels of the image that a capture draws, from 1 to `graphics::Image::kMaxSide` on a side, and the most pixels on a side of each tile that draws a part of it, a multiple of `kTileAlignment`, or nothing for the largest tile that the device draws up to `kTileSize`.
    struct CaptureOptions {
        int width = 0;
        int height = 0;
        std::optional<int> tileSize{};
    };

    // The image that a capture drew, the count of the tiles that drew it, and the sentences that say how the capture draws what the camera names differently from a view on the screen, so every tile draws its part the same way.
    struct Capture {
        graphics::Image image{};
        int tiles = 0;
        std::vector<std::string> changes{};
    };

    using CaptureCallback = std::function<void(core::Result<Capture> capture)>;

    // The pixels of the image around each tile of a capture that its view draws too, so the effects that read around a pixel find what lies there, which bounds what an effect reads away from a pixel, the largest tile that a capture takes by default, the multiple of pixels that tiles start at, so the images of every size that the effects shrink a view into meet on whole pixels, the most pixels on a side of the view that measures the automatic exposure of a capture, and the most frames that a tile draws while its effects and then its antialiasing each gather the `ViewEffect3D::kNoiseFrames` frames that a still view keeps.
    static constexpr int kGuardBand = 384;
    static constexpr int kTileSize = 2048;
    static constexpr int kTileAlignment = 64;
    static constexpr int kExposureSide = 1024;
    static constexpr int kMaxTileFrames = 2 * static_cast<int>(ViewEffect3D::kNoiseFrames);

    // Draws the world through the camera into an image of the size of the options over the next frames, in tiles that each draw a part of the image with a guard band of `kGuardBand` pixels around it, so the image may be larger than the largest image the device holds, and hands the image to `done` on the frame thread, or nothing with the sentence that says why. Each tile draws frames until its effects and its antialiasing hold still, at most `kMaxTileFrames`, the automatic exposure of the camera measures the whole view once and holds in every tile, the noise and the jitter of every tile follow its place in the whole image, and an effect that reads farther than the guard band reads as far as the band in every tile, which `Capture::changes` states, so the tiles meet without a seam. A capture draws the whole view of the camera, without its viewport and its scissor, the world and the camera as they are when the call is made, and one capture after another. Throws `std::invalid_argument` without a world, for a stereo camera, a size or a tile size outside its range, and for every camera that `render` refuses.
    void capture(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, const CaptureOptions& options, CaptureCallback done, core::Lifetime owner = {});

    // The layout of the image of a panorama: the six faces of a cube side by side in the order positive x, negative x, positive y, negative y, positive z and negative z of the axes of the camera, with the rows of each face from the top, as graphics APIs lay out cube textures, or an equirectangular image twice as wide as it is high, whose rows run from straight up to straight down and whose middle column looks where the camera looks, turning right toward its right edge, as the photos and videos of virtual reality take it.
    enum class PanoramaLayout : std::uint8_t {
        Cube,
        Equirectangular,
    };

    // The layout of a panorama and the size in pixels of a side of each face of a cube, or of the height of an equirectangular image.
    struct PanoramaOptions {
        PanoramaLayout layout = PanoramaLayout::Equirectangular;
        int size = 1024;
    };

    // Draws the world in every direction around the camera into a panorama over the next frames, through captures of views that each see a part of it, and hands the image to `done` on the frame thread, or nothing with the sentence that says why. A camera with stereo draws a panorama for each eye apart by its eye separation, the eye on the left of each direction and the eye on the right, as stereo panoramas do, which stack with the left eye on top unless the stereo swaps its eyes. The views toward straight up and straight down stand between the eyes, so the depth of a stereo panorama fades out above and below 55 degrees. Every view keeps the exposure of the camera without its automatic exposure, so every direction shows the same light, and draws `kPanoramaMargin` pixels past its part, where an effect of the screen that reads farther may show a seam, which `Capture::changes` states. The panorama turns with the camera and ignores its projection, its viewport and its scissor. Throws `std::invalid_argument` without a world, for a size whose image would be larger than `graphics::Image::kMaxSide` on a side or below 1, a camera with an oblique plane or a background image, and for every camera that `capture` refuses.
    void capturePanorama(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, const PanoramaOptions& options, CaptureCallback done, core::Lifetime owner = {});

    // The pixels that each view of a panorama draws past its part, and the count of the slices of each eye of a stereo panorama around the horizon.
    static constexpr int kPanoramaMargin = 32;
    static constexpr int kPanoramaSlices = 24;

    // The side in pixels of each face of a sky that `captureSky` draws.
    struct SkyOptions {
        int resolution = 256;
    };

    using SkyCallback = std::function<void(core::Result<void> captured)>;

    // Draws the world in the six directions of its axes around the position of the camera into six images of linear light, which become the faces of the sky of the environment once one frame drew all of them with everything they show, its surfaces, which may still compile, and the light of its sky and its probes, and calls `done` on the frame thread once the environment holds them, or with the failure that says why it could not. Each face is a view of a right angle with the settings of the camera, without its turn, its exposure, its automatic exposure, its post chain with the tone mapping, its effects of the screen, its antialiasing, its stereo, its viewport and its scissor, so the faces hold the light of the world as the views that read the environment take it, such as the surroundings that a shiny object reflects where it stands. The environment becomes a sky of faces with its other options as they were and bakes the faces as it bakes every sky. Throws `std::invalid_argument` without a world, for a resolution outside 1 to `lighting3d::Environment3D::kMaxResolution`, a camera with an oblique plane or a background image, on a device that draws no 3D views into images of half floats, and for every camera that `render` refuses.
    void captureSky(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, lighting3d::Environment3D environment, const SkyOptions& options, SkyCallback done, core::Lifetime owner = {});

    using ImpostorCallback = std::function<void(core::Result<Impostor3D::Baked> impostor)>;

    // Bakes the impostor of a model, a mesh with its materials such as a tree that the app grew, from the views of its finest level of detail at rest, and calls `done` on the frame thread with the impostor, or with the failure that says why it could not. The views draw over the next frames, a few in each, without light and without the wind of the scene, one bake after another, and the images take the base color, the normal, the depth, the occlusion, the roughness and the metallic share of the surfaces, while the light that a material gives off stays out of them. A surface shader of the app gives its base color, its normal and its roughness. The renderer keeps the mesh and the materials while anything holds one of the images, and draws the images again over the frames after another GPU device replaced a lost one. Throws `std::invalid_argument` for a mesh that is no mesh or covers a single point, no materials, a material that blends, options out of range, images larger than the device holds, a device that samples no depth or draws into no half floats, and a feature of the app or a variant of a surface shader that the views need and miss.
    void bakeImpostor(const Mesh3D& mesh, std::vector<Material3D> materials, const Impostor3D::Options& options, ImpostorCallback done, core::Lifetime owner = {});

    // The sentence that says why a device bakes no lightmaps.
    static constexpr std::string_view kUnbakedLightmaps = "This device lacks compute programs that read 8 storage buffers, so it bakes no lightmaps. Bake them ahead with \"haylen app bake lightmaps\".";

    // Whether the device bakes lightmaps, which takes what the path tracing of cameras takes.
    [[nodiscard]] bool canBakeLightmaps() const noexcept;

    using LightmapCallback = std::function<void(core::Result<LightmapBake3D::Result> lightmap)>;
    using LightmapProgress = std::function<void(float share)>;

    // Gathers the light that reaches an instance of a mesh of the world into a lightmap over the next frames, through paths that the GPU follows, and calls `done` on the frame thread with the light of its texels, or with the failure that says why it could not. It hands the share that is done, from 0 to 1, to `progress` as it grows. The light lies on the second texture coordinates of the mesh, which run from 0 to 1 without two triangles in one place. The bake keeps the places of the instances, their surfaces and the lights as they are in the frame in which it has read every mesh, whatever moves later, and takes the environment of the world as it is while it gathers. One bake runs after another, and a bake starts over after another GPU device replaced a lost one. Throws `std::invalid_argument` without a world, for a value of the options out of its range, an instance that takes no lightmap, such as one whose mesh lacks the coordinates or bends, a light of another world, on a device that bakes none, and without the feature `pathTracing` of the app.
    void bakeLightmap(std::shared_ptr<RenderWorld3D> world, MeshInstance3D instance, LightmapBake3D options, LightmapCallback done, LightmapProgress progress = {}, core::Lifetime owner = {});

    using PrepareCallback = std::function<void(core::Result<void> prepared)>;

    // Compiles the pipelines that the views of the world through a camera with these settings need before the first of them shows, such as behind a loading screen, and calls `done` on the frame thread once they are ready, or with the failure that says why they could not. Over the next frames the renderer draws the world as it is in each of them into a small image that nobody sees: one instance for all those that share a mesh, materials, layers and shadows, at every level of detail, whether it is hidden, far away or out of the sight of the camera, besides an instance that shows none of its copies, with its casters for the shadow maps of the lights that the camera sees and with the effects, the antialiasing and the tone mapping of the camera. The views of the app draw on meanwhile, and one preparation runs after another. A world that gains a mesh or a material of another kind later compiles what that kind needs once it draws. Throws `std::invalid_argument` without a world, for a stereo camera and for every camera that `render` refuses.
    void prepareWorld(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, PrepareCallback done, core::Lifetime owner = {});

    // Where a pick looks: the point in the units of the destination, the destination that the camera lays its view out on, as `Camera3D::getRay` takes them, the size of that view in pixels, the layers of the instances it finds besides those of the camera, and the least alpha that a blended surface counts with, from 0 to 1.
    struct PickOptions {
        math::Vec2 point{};
        math::Rect2D destination{};
        math::Vec2 pixels{};
        std::uint32_t layers = 0xFFFFFFFFU;
        float minAlpha = 0.01F;
    };

    // The nearest surface under the point of a pick: its instance, the copy of its batch, 0 for an instance without a batch, its submesh, the point of the world that the pixel shows and its distance along the ray of the camera through the point.
    struct Pick {
        MeshInstance3D instance{};
        std::uint32_t copy = 0;
        std::uint32_t submesh = 0;
        math::Vec3 point{};
        float distance = 0.0F;
    };

    using PickCallback = std::function<void(core::Result<std::optional<Pick>> pick)>;

    // Finds the surface that the camera shows at a point through the GPU, which draws the surfaces around the one pixel under the point with their numbers in the next frame, and hands it to `done` on the frame thread in a later frame, never waiting for the GPU: nothing where no surface lies, and the failure that says why for a pick that could not draw. It finds what the shaders draw, a mesh that needs no copy on the CPU, a surface that its shader moves, the holes of a masked texture and an effect of particles alike, while `RenderWorld3D::raycast` answers at once from the pickable meshes, with the triangle, the normal and the texture coordinates. A surface of the overlay queue lies in front of every other, a cloud of splats covers no surface, and the pick sees the world as the frame draws it and the camera as it is when the call is made. Every pick draws in the same frame as the others. The picks draw through the variants of the masks of outlines, so the app declares the feature `outlines` of `graphics3d.features`, and `alphaMask` for the blended surfaces with a texture or colors of vertices. Throws `std::invalid_argument` without a world, for a stereo camera, a view smaller than a pixel, an alpha outside its range, on a device that samples no depth image, and for every camera that `render` refuses.
    void pick(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, const PickOptions& options, PickCallback done, core::Lifetime owner = {});

    // Draws the next frame of the capture, the sky, the preparation and the picks that run and the next faces of the reflection probes, which the 3D plugin calls once in every frame after the app drew, and whether a capture, a sky, a preparation or a pick waits or runs, which keeps an app that redraws on change drawing. Until the app showed a complete frame, a reflection probe draws its whole capture in one frame, since nothing moves on the screen yet and the splash screen waits for its light.
    void drawCaptures(bool appShown);
    [[nodiscard]] bool isCapturing() const noexcept;

    // Whether a view or a capture of the frame waited for the shader packages of 3D, which start reading on the I/O pool at the first view, group, capture or anchor and keep the views and the captures from drawing until they finished, so no frame waits for a read. The 3D plugin marks such a frame incomplete, so the splash screen stays and an app that redraws on change keeps drawing.
    [[nodiscard]] bool isReadingShaders() const noexcept;

    // Whether the frame skipped draws whose pipelines the device still compiles in the background, which the pipelines of the surfaces of the views do on every device that compiles in the background, so the views of the frame start every pipeline they need at once. A view of such a frame shows nothing and starts its history over, a tile of the shadows whose casters waited draws again, and a capture draws its step again. The 3D plugin marks such a frame incomplete and asks for the next one, so the splash screen stays until every pipeline is ready.
    [[nodiscard]] bool isCompilingPipelines() const noexcept;

    // Whether the last frame left draws out of its views, also of those that show without them until their programs are ready, so an app that redraws on change keeps drawing.
    [[nodiscard]] bool isAwaitingDraws() const noexcept;

    // Whether a view of the frame drew an environment whose first bake waits for the GPU to hand back the harmonics of its ambient light, which takes a few frames. The 3D plugin marks such a frame incomplete and asks for the next one, so the splash screen stays until the light of the environment is whole.
    [[nodiscard]] bool isBakingEnvironments() const noexcept;

    // Moves the clock of the reflection probes and the grids of light probes that capture by an interval, which the 3D plugin does in every frame, also in those that an app that redraws on change skips.
    void advanceProbes(double seconds) noexcept;

    // Whether a reflection probe or a grid of light probes that the last frame saw has a capture to draw, or a volume of voxels that it read still takes surfaces or light, which asks for the next frame.
    [[nodiscard]] bool isCapturingProbes() const noexcept;

    // Whether a bake of an impostor has views to draw or hands its impostor out in the next frame, which asks for that frame.
    [[nodiscard]] bool isBakingImpostors() const noexcept;

    // Whether a lightmap bakes or waits for its turn, which asks for the next frame.
    [[nodiscard]] bool isBakingLightmaps() const noexcept;

    // Whether a view of the frame sees a reflection probe that has no light yet, a grid of light probes small enough to wait for or a volume of voxels that holds no light to show. The 3D plugin marks such a frame incomplete, so the splash screen stays until their first light shows.
    [[nodiscard]] bool isAwaitingProbes() const noexcept;

    // Measures how much of the anchor the first view of its camera sees in each frame, from the depth of its G-buffer, which the view then draws in the frames that measure, and hands the share to the anchor a frame or more later. A view measures only when its camera, its world or the point of an anchor changed since it last measured, so a frame that changes nothing measures nothing. The renderer holds the anchor while anything else owns it, and adding it twice changes nothing. Throws `std::invalid_argument` without an anchor.
    void addAnchor(const std::shared_ptr<Anchor3D>& anchor);
    void removeAnchor(const Anchor3D& anchor);
    [[nodiscard]] bool hasAnchor(const Anchor3D& anchor) const noexcept;

    // The range and direction of depth that the views draw with, and the formats of their color and depth images: for the views of cameras without a color format, half floats where the device draws, blends and filters them and sRGB bytes elsewhere, and floats for depth where the device draws them. A view that draws a surface with a stencil holds its depth in a format with one instead.
    [[nodiscard]] const DepthConvention3D& getDepthConvention() const noexcept;
    [[nodiscard]] gpu::Device::PixelFormat getColorFormat() const noexcept;
    [[nodiscard]] gpu::Device::PixelFormat getDepthFormat() const noexcept;

    // The tier of the renderer on its device, which decides how some effects of the screen run.
    [[nodiscard]] Tier3D getTier() const noexcept;

    // What the renderer does on its device, worked out from the capabilities of the device before any view draws: how each feature that depends on the device runs, and each effect and antialiasing that is connected, those of plugins included, under the name that a camera gives it, with the sentence that says why where it does not run as itself.
    [[nodiscard]] Capabilities3D getCapabilities() const;

    // The samples of each pixel of the views of the cameras that name none, without an antialiasing that gathers samples over frames: those of the quality, or for a quality that leaves them to the device 4, and in both cases at most what the device draws in the formats of the views.
    [[nodiscard]] int getDefaultSamples() const noexcept;

    // Adds an effect that views run on their surfaces when their cameras name it, under a name that no connected effect holds, and returns the connection that removes it, which also ends with its owner, while a blocked connection keeps the views from running the effect. An effect that the device cannot run leaves its images to the effects around it, and the log says once why an effect runs another way or not at all. The renderer offers `AmbientOcclusion3D` as `ambientOcclusion`, `ContactShadows3D` as `contactShadows`, `ScreenReflections3D` as `screenReflections`, `ScreenGlobalIllumination3D` as `screenGlobalIllumination` and `VoxelGlobalIllumination3D` as `voxelGlobalIllumination`, each with its default options. Throws `std::invalid_argument` for an empty name, no effect or a name that a connected effect holds.
    core::Connection addEffect(std::string name, std::shared_ptr<ViewEffect3D> effect, core::Lifetime owner = {});

    // Adds an antialiasing that views take when their cameras name it, under a name that no connected antialiasing holds, and returns the connection that removes it, which also ends with its owner, while a blocked connection leaves the views of the cameras that name it without antialiasing. An antialiasing that the device cannot run leaves the views to their samples, and the log says once why. The renderer offers `TemporalAntialiasing3D` as `temporal`, `Fxaa3D` as `fxaa` and `Smaa3D` as `smaa`, each with its default options. Throws `std::invalid_argument` for an empty name, no antialiasing or a name that a connected antialiasing holds.
    core::Connection addAntialiasing(std::string name, std::shared_ptr<Antialiasing3D> antialiasing, core::Lifetime owner = {});

    // Adds an effect of the lens that views run on their light when their cameras name it in `post.effects`, under a name that no connected effect of the lens holds, and returns the connection that removes it, which also ends with its owner, while a blocked connection keeps the views from running it. An effect that the device cannot run leaves the light as it is, and the log says once why. The renderer offers the effects of the engine the same way, each with its default options under the name that its class gives, such as `Bloom3D` as `bloom`. Throws `std::invalid_argument` for an empty name, no effect or a name that a connected effect of the lens holds.
    core::Connection addPostEffect(std::string name, std::shared_ptr<PostEffect3D> effect, core::Lifetime owner = {});

    // Returns the connected effect of the lens of the name, or null when no connected effect holds it, so a tool reads the class of the effect that a camera names.
    [[nodiscard]] std::shared_ptr<PostEffect3D> findPostEffect(std::string_view name) const;

    // Adds a tone mapping that views take when their cameras name it, a shader compiled from a source that includes `haylen/3d/output3d.glsl`, under a name that no connected tone mapping holds, and returns the connection that removes it, which also ends with its owner, while a blocked connection keeps the cameras that name it from drawing. The renderer offers `agx`, `aces`, `reinhard`, `cineon`, `neutral` and `none` the same way. Throws `std::invalid_argument` for an empty name, a shader without the eight programs of a tone mapping, or a name that a connected tone mapping holds.
    core::Connection addToneMapping(std::string name, graphics::Shader shader, core::Lifetime owner = {});

    // A pass of the views that draws the mesh instances whose layers share a bit with its layers once more, each submesh whose material holds one of its tags, or each one for a pass without tags, with its material in place of the material of the submesh, at its point of the frame: among the surfaces of the view, in the queue that the alpha mode of its material picks, as a shell, a coat or a second look does, or over every surface of the view without a test of depth, sorted from back to front, as a silhouette that shows through walls does. The draws of a pass take the mesh, the transform, the tint, the level of detail, the skin and the morphs of their instance, cast no shadow and take no outline and no mask of the post chain.
    struct PassOptions {
        enum class Point : std::uint8_t {
            Surfaces,
            Overlay,
        };

        Material3D material{};
        Point point = Point::Surfaces;
        std::uint32_t layers = 0;

        // The tags of the materials whose submeshes the pass draws, such as `water`, or none for every submesh of the instances of its layers.
        std::vector<std::string> tags{};
    };

    // Adds a pass that every view draws, under a name that no connected pass holds, and returns the connection that removes it, which also ends with its owner, while a blocked connection keeps the views from drawing it. Throws `std::invalid_argument` for an empty name, no material, no layer, an empty tag or a name that a connected pass holds.
    core::Connection addPass(std::string name, PassOptions options, core::Lifetime owner = {});

    // The time of the frame in seconds, which the automatic exposure of the views moves by, and whether a view of the frame adapts its exposure, runs an effect whose images still change while the view holds still, draws a surface that moves with the running time of its world, such as water or grass, or shows the light of a sky that still follows its sun, which keeps an app that redraws on change drawing. The 3D plugin hands the renderer the real time of every frame.
    void setFrameSeconds(float seconds) noexcept;
    [[nodiscard]] bool isSettling() const noexcept;

    // What every view shows in place of the light of its surfaces, besides the views whose camera names a debug view of its own, the captures, the picks and the skies that the world reads. Throws `std::invalid_argument` for a view that the device or the features of 3D of the app cannot draw.
    void setDebugView(DebugView3D value);
    [[nodiscard]] DebugView3D getDebugView() const noexcept;

    // Whether the person asked the system for less motion, which the effects of the lens of the views follow. The 3D plugin hands the renderer the setting of the accessibility of the platform in every frame.
    void setReducedMotion(bool value) noexcept;

    // What the renderer takes away from the quality at the moment to keep the frames in their budget, or none while the `adaptive` of the quality is off.
    [[nodiscard]] std::optional<QualityAdaptation3D> getQualityAdaptation() const;

    // How hot the device is and whether it saves power, and then the time of the last frame that the GPU finished, or none where the device does not measure it, with the seconds between two frames of the app and those that the frame thread worked on the frame before, which the adaptive quality follows. The 3D plugin hands the renderer them in every frame.
    void setHeat(platform::ThermalState thermal, bool powerSaving) noexcept;
    void setGpuTime(const std::optional<gpu::Device::GpuFrameTime>& time, double interval, double work);

    // How far the path traced image that the camera shows of the world is, or none for a camera without path tracing. The answer holds for the world and the camera as they are now, so it is `Preparing` without a sample as soon as either one changed, before a frame draws it.
    [[nodiscard]] std::optional<PathTracing3D::Progress> findPathTracing(const std::shared_ptr<RenderWorld3D>& world, const Camera3D& camera) const;

    // Sets a uniform of a collection of the parameters of the scene, which the blocks `scene_<collection>` of the shaders of surfaces, raw materials and post materials read in every view from the next frame, takes a collection away and returns them all, as `Parameters3D` describes, while `Camera3D::parameters` holds those of each view. A name that ends in `_before` is the one of a uniform that the renderer fills with what the frame before drew, so setting it throws `std::invalid_argument`.
    void setParameters(std::string_view collection, std::string_view uniform, std::span<const float> numbers);
    void setParameters(std::string_view collection, std::string_view uniform, math::Color color);
    bool removeParameters(std::string_view collection) noexcept;
    [[nodiscard]] const Parameters3D& getParameters() const noexcept;

    // The pixels of the destination in a point of the screen, which the widths of the outlines of mesh instances are in. The 3D plugin hands the renderer the density of the window in every frame. Throws `std::invalid_argument` for a number that is not above 0.
    void setPixelsPerPoint(float value);

    // The brightest light that the screen shows as a multiple of the white of standard content, which the tone mappings of the views on the screen map their light to, while views of render targets and captures keep the standard range. The 3D plugin hands the renderer the headroom of the display of the window in every frame for a GPU device of extended range, and 1 otherwise. Throws `std::invalid_argument` for a number below 1.
    void setScreenHeadroom(float value);

    // The colors that the screen shows, whose gamut the views on the screen with a camera of sRGB output fit their light into: sRGB, or Display P3 for a window whose swapchain shows it, as `gpu::Device::getGamut` tells, where those views write the colors beyond sRGB as colors of sRGB whose curve continues below 0, which the image of the screen keeps until the frame composer takes it to the swapchain. The 3D plugin hands the renderer the colors of the window as it starts. Throws `std::invalid_argument` for linear colors, which no screen shows.
    void setScreenColorSpace(graphics::Texture::ColorSpace value);

    [[nodiscard]] std::uint32_t getLightBudget() const noexcept;

    using QualityCallback = std::function<void(bool applied)>;

    // Changes what the renderer spends on light and shadow while the app runs, and calls `done` on the frame thread with true once the views draw with it. A quality of another shadow filter first compiles what the views of the app need with it, over the next frames, while they draw on with the quality they have, so no surface leaves the screen, and any other takes effect in the frame that the app draws next. Another change before that takes its place, whose `done` is called with false, as it is when the renderer stops, and a change whose owner ends leaves the quality as it is without a word. Throws `std::invalid_argument` as `Quality3D::check` does.
    void setQuality(const Quality3D& value, QualityCallback done = {}, core::Lifetime owner = {});

    // Takes the change of the quality that waits once its programs are there, which the 3D plugin calls once in every frame before the app draws, so every view of the frame draws with one quality.
    void takeQuality();

    // The quality that the views draw with, and whether a change of it waits, which keeps an app that redraws on change drawing.
    [[nodiscard]] const Quality3D& getQuality() const;
    [[nodiscard]] bool isChangingQuality() const noexcept;

    // Places the mesh instances of render worlds that something else moves for the pick of the debug tools, such as the mesh component of 3D nodes, whose instances the app moves through their node.
    class PickSource {
      public:
        virtual ~PickSource() = default;

        // Sets the transform that the app edits, in the space of its parent, the matrix of that space and whether `move` takes another transform for an instance that this source places and returns `true`, or returns `false` for an instance that it does not place.
        virtual bool place(const RenderWorld3D& world, MeshInstance3D instance, debug::Picking::Placement3D& placement) const = 0;

        // Gives an instance that this source placed as movable another transform in the space of its parent, which the drag of the gizmo of the inspector left.
        virtual void move(RenderWorld3D& world, MeshInstance3D instance, const math::Mat4& transform) const = 0;
    };

    // Hands the views that draw on the screen to the picking of the debug tools, or to none with null, so the mesh instances of their worlds offer themselves while the picking looks for a hit or follows a selection: the nearest instance under the point of a pick, which the ray of the view finds through `RenderWorld3D::raycast`, and the selected instance in every view that draws it. An instance offers its transform in the world and takes another one as `RenderWorld3D::setTransform` does, unless a source of picks places it, which then moves it. A view of a stereo camera, a group camera or a capture offers nothing. The picking must outlive the renderer or be removed first.
    void setPicking(debug::Picking* value) noexcept;

    // Whether the views offer their instances now, and whether the picking looks for its hit in this frame, so a drawer records what its tags name.
    [[nodiscard]] bool isPicking() const noexcept;
    [[nodiscard]] bool isPickSearching() const noexcept;

    // The tag of the picking that names a mesh instance of a world, whose owner is the world and whose item the instance.
    [[nodiscard]] static debug::Picking::Tag getPickTag(const RenderWorld3D& world, MeshInstance3D instance) noexcept;
    [[nodiscard]] static MeshInstance3D getPickInstance(const debug::Picking::Tag& tag) noexcept;

    // Adds a source of picks under a name that no connected source holds, and returns the connection that removes it, which also ends with the owner. The first source in the order of their names that places an instance has it.
    core::Connection addPickSource(std::string name, std::shared_ptr<const PickSource> source, core::Lifetime owner = {});

    // Draws into the debug drawing of a view of 3D, which the renderer hands a drawer in every view of every frame while the debug drawing of its name is on.
    using DebugDrawer = std::function<void(DebugDraw3D& draw)>;

    // Adds a drawer to the debug drawing of its name, such as `navigation3d`, which several drawers may share and which the debug plugin turns on and off with the drawings of 2D, and returns the connection that removes it, which also ends with its owner, while a blocked connection keeps it from drawing. The drawer draws in the frames whose views the renderer draws while the drawings of the debug plugin hold its drawing on, and never without the debug plugin. Throws `std::invalid_argument` for an empty name or no drawer.
    core::Connection addDebugDrawer(std::string name, DebugDrawer drawer, core::Lifetime owner = {});

    // The debug drawing that code fills at any moment of the update or the drawing of the app, whose lines and labels show in every view of 3D but those of captures, for one frame or for the seconds of their duration, whichever debug drawings are on. Its circles that name no plane face the axis `z`. Its labels show only while the app has the debug plugin, which draws them.
    [[nodiscard]] DebugDraw3D& getDebugDraw() noexcept {
        return debugDraw;
    }

    // The debug drawings of the debug plugin, which the 3D plugin hands the renderer as it starts, or none without the plugin. The renderer adds its drawers there under an owner that it makes with `lifetimes`, and ends the owner before it ends itself.
    void setDrawings(debug::DrawingsClient value, core::LifetimesClient lifetimes);

    // Adds the drawing of `getDebugDraw` to the debug drawing of every view of the frame and hands it to the drawers of the debug drawings that are on, through `haylen.debug.Drawings`, so the drawers of the renderer and of plugins fill it in meters, and then to `mark`, which marks what the person selected in the inspector whichever drawings are on, unless it is empty. The 3D plugin calls it once in every frame after the app drew, in the stage `overlay`. A view that has lines draws them over its image, and while a line tests its depth, the view keeps the depth of its surfaces in a G-buffer, where the device samples it and the app keeps the feature `screenEffects` or `transmission`, and otherwise draws its lines over every surface and the log says once why. Throws `std::logic_error` outside the drawing of a frame.
    void drawDebug(const DebugDrawer& mark);

    // The camera of the first view of the world that the last frame drew on the screen or into the eyes of an XR session, or null for a world that no such view showed.
    [[nodiscard]] const ActiveView* findActiveView(const RenderWorld3D& world) const noexcept;

    [[nodiscard]] const Stats& getStats() const noexcept;

    // What the views of the last frame drew with less than the app asked for, because of the device or of a limit, one entry for each kind and name, which hold until the next frame. The lights and decals past their limits and the draws that wait stand in the statistics alone.
    [[nodiscard]] std::span<const Degradation3D> getDegradations() const noexcept;
    [[nodiscard]] static Memory readMemory();
    void reportStats(debug::Counters& counters) const override;

    void beginFrame(graphics::FrameComposer& composer) override;
    void closeEntry() override;
    void prepare(graphics::FrameComposer& composer) override;
    void upload(graphics::FrameComposer& composer) override;
    [[nodiscard]] bool readsScreen() const override;
    [[nodiscard]] bool usesWindowDepth() const override {
        return false;
    }
    void addOffscreenPasses(graphics::FrameComposer& composer, std::size_t entry) override;
    void addCompositePasses(graphics::FrameComposer& composer, std::size_t entry, graphics::FrameTarget& target) override;
    void endFrame() noexcept override;

  private:
    friend class SessionViews3D;
    struct State;

    void requireRunning() const;
    template <typename Callback> [[nodiscard]] bool refuseUnseen(Callback& done, const core::Lifetime& owner) const;

    // Renders the passes of a view in a step of the render graph, and draws an entry into the pass of its destination.
    void renderView(graphics::FrameComposer& composer, std::size_t entry);
    void composite(std::size_t entry, const graphics::FramePass& pass);

    // Keeps the camera of a view of the size in pixels as the active view of the world, unless an earlier view of the frame gave the world one.
    void noteActiveView(const std::shared_ptr<RenderWorld3D>& world, const Camera3D& camera, math::Vec2 size);

    // Adds the views of a group camera as `renderGroup` describes and returns the view of the first subcamera that shows, which leads the others, or nothing when none shows.
    std::optional<std::size_t> addGroup(const std::shared_ptr<RenderWorld3D>& world, const Camera3D& group, std::span<const Camera3D* const> subcameras, const ViewOptions& options);

    // Makes two views of the frame the eyes of one image of two layers, the first eye in the first layer, so the second follows the preparation of the first and both draw in one pass of two views in each frame where the device and the views allow it.
    void pairEyes(std::size_t first, std::size_t second);

    std::unique_ptr<State> state;
    DebugDraw3D debugDraw;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Renderer3D::PassOptions::Point> : EnumTable<haylen::graphics3d::Renderer3D::PassOptions::Point> {
    static constexpr std::array<Entry, 2> kNames{{{"surfaces", Value::Surfaces}, {"overlay", Value::Overlay}}};
};

template <> struct EnumNames<haylen::graphics3d::Renderer3D::PanoramaLayout> : EnumTable<haylen::graphics3d::Renderer3D::PanoramaLayout> {
    static constexpr std::array<Entry, 2> kNames{{{"cube", Value::Cube}, {"equirectangular", Value::Equirectangular}}};
};

} // namespace haylen::core
