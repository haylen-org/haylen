#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "3d/graphics/AirTables3D.hpp"
#include "3d/graphics/ClipCap3D.hpp"
#include "3d/graphics/CloudVolumes3D.hpp"
#include "3d/graphics/DepthPyramid3D.hpp"
#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/EnvironmentBaker3D.hpp"
#include "3d/graphics/FogGrid3D.hpp"
#include "3d/graphics/ImpostorBakes3D.hpp"
#include "3d/graphics/LightClusters3D.hpp"
#include "3d/graphics/LightCulling3D.hpp"
#include "3d/graphics/LightRecord3D.hpp"
#include "3d/graphics/LightsBlock3D.hpp"
#include "3d/graphics/LodLevels3D.hpp"
#include "3d/graphics/LodPrograms3D.hpp"
#include "3d/graphics/MeshState3D.hpp"
#include "3d/graphics/OcclusionBuffer3D.hpp"
#include "3d/graphics/Outline3D.hpp"
#include "3d/graphics/PathTracer3D.hpp"
#include "3d/graphics/ProbeFace3D.hpp"
#include "3d/graphics/RecordStream3D.hpp"
#include "3d/graphics/Registration3D.hpp"
#include "3d/graphics/ScreenShadows3D.hpp"
#include "3d/graphics/ShadingRates3D.hpp"
#include "3d/graphics/ShadowPlanner3D.hpp"
#include "3d/graphics/SkyShader3D.hpp"
#include "3d/graphics/SkySight3D.hpp"
#include "3d/graphics/SplatOrders3D.hpp"
#include "3d/graphics/StereoViewBlock3D.hpp"
#include "3d/graphics/SurfaceMask3D.hpp"
#include "3d/graphics/SurfaceTraits3D.hpp"
#include "3d/graphics/ViewBlock3D.hpp"
#include "3d/graphics/ViewSight3D.hpp"
#include "haylen/3d/graphics/Antialiasing3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/DebugDraw3D.hpp"
#include "haylen/3d/graphics/DebugView3D.hpp"
#include "haylen/3d/graphics/DepthConvention3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/PostEffect3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/SceneDepth3D.hpp"
#include "haylen/3d/graphics/ViewCells3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/graphics/ViewTile3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/Fog3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/lighting/LightProfile3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// A view of the frame, whose slot keeps its images, its list of draws and its list of lights for the same view of later frames.
struct ViewState3D {
    // A light of the world that a view may take, with the rank it takes it by, the lights without a position first and then those that shine strongest at the camera, and the share of its light that its distance from the camera leaves.
    struct LightCandidate {
        bool positional = false;
        float strength = 0.0F;
        float share = 1.0F;
        std::uint32_t place = 0;
    };

    // A decal that a view can show: its place in the world, the share of its color that its distance from the camera leaves, how much of the view it covers, and its order and turn, in which the decals of a view lie over each other.
    struct DecalCandidate {
        std::uint32_t place = 0;
        float share = 1.0F;
        float cover = 0.0F;
        int order = 0;
        std::uint64_t turn = 0;
    };

    // The box of a reflection probe or of a grid of light probes that a view can take: its place in the world, how much of the view it covers, and its priority, its volume and its turn, which order the boxes of a view.
    struct BoxCandidate {
        std::uint32_t place = 0;
        int level = 0;
        float cover = 0.0F;
        int priority = 0;
        float volume = 0.0F;
        std::uint64_t turn = 0;
    };

    // A block of copies that a view shows at a level of detail, with the step of its change of level, as `DrawItem3D::fade` counts it.
    struct SeenBlock {
        std::uint32_t block = 0;
        std::uint32_t level = 0;
        int fade = 0;
    };

    // The levels of the blocks of one batch in a view, with the last frame that showed the batch.
    struct BlockLevels {
        LodLevels3D levels;
        std::uint64_t frame = 0;
    };

    // A cap that a view draws, with the submesh whose material asks for it.
    struct Cap {
        ClipCap3D shape;
        std::uint32_t submesh = 0;
    };

    // What a view does with an instance of its world: it draws the visible ones and counts the ones that its frustum, their draw distance or its occluders cull, while it never asks for a hidden one.
    enum class Verdict : std::uint8_t {
        Hidden,
        Outside,
        Distant,
        Occluded,
        Visible,
    };

    // A light of a view that casts its shadows as volumes or onto a plane: its place among the lights of the world and its channel of the occlusion image, 1 for green, 2 for blue and 3 for alpha.
    struct ScreenShadow {
        std::size_t place = 0;
        int channel = 1;
    };

    // A pass of the views that a view draws in its frame: its material, the layers of the instances it draws and whether it draws over every surface.
    struct MaterialPass {
        Material3D material;
        std::uint32_t layers = 0;
        std::span<const std::string> tags{};
        bool overlay = false;
    };

    // A mask of the effects of the post chain of a view: the layers and the stencil that its instances match, whether it draws through the projection of the frame with its jitter, as the effects of the scene see the view, the draws of the instances it covers, one instance each, and its images.
    struct PostMaskPass {
        std::uint32_t layers = 0;
        std::optional<std::uint8_t> stencil{};
        bool jittered = false;
        std::vector<DrawItem3D> draws{};
        SurfaceMask3D mask{};
    };

    // What changes the programs of every surface of a view: lights with shadow maps, point and spot lights among them, lights whose shadows come from the screen, and the effects of the world, its fog, its decals, its probes and the lights that need more than the plain ones.
    struct LightTraits {
        bool maps = false;
        bool lamps = false;
        bool screen = false;
        bool effects = false;

        friend bool operator==(const LightTraits&, const LightTraits&) = default;
    };

    // An instance that stands for every one of its world with the same mesh, materials, layers, shadows, stencil and cuts in a view that prepares, at one level of detail.
    struct PreparedInstance {
        std::uint32_t place = 0;
        std::uint32_t level = 0;
    };

    // What a view shows of a group of levels of detail: its level, the step at which the whole group fades with the group around it, above 0 as it comes and below 0 as it leaves, and whether that group shows another level.
    struct SeenGroup {
        LodLevels3D::Shown shown{};
        int step = 0;
        bool hidden = false;
    };

    // A surface of a level of detail that fades, with the place of the level among those that the view asked for in the frame.
    struct AskedDraw {
        DrawItem3D draw{};
        std::size_t level = 0;
    };

    // An environment that the materials of the draws of a view reflect in place of the environment of the view, with its bake of the frame and the lights block of the view with the reflection of that environment, in a buffer of its own that the lit draws of those materials bind, and whether a draw of the frame lists it.
    struct ReflectionEnvironment {
        lighting3d::Environment3D environment;
        std::optional<EnvironmentBaker3D::Bake> bake{};
        bool listed = false;

        // Whether its first bake waits for its programs, until which the surfaces that reflect it stay out of the view.
        bool awaited = false;
        LightsBlock3D lights{};
        graphics::Buffer buffer{};
        std::optional<LightsBlock3D> written{};
    };

    // The images of a step between the surfaces of a view and its output, which the step writes the light into in turns, with as many for the added light of a view that keeps it, and what they were made as.
    struct StepImages {
        struct Shape {
            std::size_t count = 0;
            bool adds = false;
            int width = 0;
            int height = 0;
            gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;

            [[nodiscard]] friend bool operator==(const Shape&, const Shape&) = default;
        };

        Shape shape;
        std::array<graphics::GpuObject<gpu::Device::Image>, 3> light{};
        std::array<graphics::GpuObject<gpu::Device::Image>, 3> added{};
    };

    // What a view draws for, which tells apart the views that never take the slot of each other.
    enum class Kind : std::uint8_t {
        App,
        Feeding,
        Cells,
        Capture,
        SkyFace,
        ProbeFace,
        Impostor,
        Preparation,
        Pick,
    };

    // What a view shows, by which it finds the slot that it drew through in earlier frames, whatever views came or left before it: its kind, its world, its eye, whether it lands on the screen and otherwise the render target that it lands in. The impostors, the preparations and the picks keep nothing of their world.
    struct Identity {
        Kind kind = Kind::App;
        std::weak_ptr<const RenderWorld3D> world{};
        std::optional<Camera3D::Eye> eye{};
        bool onScreen = false;
        std::weak_ptr<graphics::RenderTargetResource> target{};

        // Whether both show the same, also in another target, since an app may draw a view into two targets in turns.
        [[nodiscard]] bool matches(const Identity& other) const noexcept;
        [[nodiscard]] bool sharesTarget(const Identity& other) const noexcept;
    };

    // The rows of the matrix that takes light from the primaries of sRGB to those of an output color space and back, with the weights of the luminance of that space.
    struct OutputSpace {
        math::Mat3 toOutput;
        math::Mat3 fromOutput;
        math::Vec3 luminance;
    };

    // The direction that each face of a sky looks along and its up, in the order of the faces of a cube.
    static constexpr std::array<std::pair<math::Vec3, math::Vec3>, 6> kSkyFaces{{{{1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}}, {{-1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}}, {{0.0F, 1.0F, 0.0F}, {0.0F, 0.0F, -1.0F}}, {{0.0F, -1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}}, {{0.0F, 0.0F, 1.0F}, {0.0F, 1.0F, 0.0F}}, {{0.0F, 0.0F, -1.0F}, {0.0F, 1.0F, 0.0F}}}};

    // The share of the radius of the ground of a background that its views see it from.
    static constexpr double kGroundReach = 0.98;
    static constexpr std::size_t kNoDraw = std::numeric_limits<std::size_t>::max();

    // The number of the slot, by which the effects keep their images of the view, what the slot shows and the last frame that a view took it in. The place of the slot in the list follows the order of the views of the frame.
    std::size_t slot = 0;
    Identity identity{};
    std::uint64_t takenFrame = 0;

    std::shared_ptr<RenderWorld3D> world;
    Camera3D camera;
    std::size_t buffer = 0;
    math::Rect2D area;
    math::Rect2D scissor;
    gpu::Device::ColorMask channels = gpu::Device::ColorMask::All;
    ViewSight3D::Lines lines = ViewSight3D::Lines::All;
    int parity = 0;
    int width = 1;
    int height = 1;
    int samples = 1;
    gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;
    bool compresses = false;
    bool unsignedLight = false;
    math::Mat4 viewMatrix;
    math::Mat4 projection;
    math::Mat4 viewProjection;
    ViewBlock3D block;
    std::array<float, 4> logDepth{};
    std::array<float, 4> fragmentDistance{};
    bool logarithmicDepth = false;
    bool prepassed = false;

    // Whether a draw of the view reads the time of the world, which keeps the view from holding still while the time goes on.
    bool readsTime = false;

    // Whether the camera weighs the blended surfaces and the device draws weighted transparency, the count of the draws that it weighs in the frame, whether the view draws its surfaces in more than one pass, so its pass keeps its samples and its depth for the passes after it, and the images of weighted transparency: the sums of light and alpha and the revealage, of one sample and a layer for each eye that the view draws, and their images of the samples of the view, which resolve into them.
    bool weighs = false;
    std::size_t weightedDraws = 0;
    std::size_t softDraws = 0;
    std::array<float, 4> depthNumbers{};
    math::Vec3 patternStart;
    bool split = false;
    graphics::GpuObject<gpu::Device::Image> weightedSums;
    graphics::GpuObject<gpu::Device::Image> revealage;
    graphics::GpuObject<gpu::Device::Image> sumSamples;
    graphics::GpuObject<gpu::Device::Image> revealSamples;
    int weightedWidth = 0;
    int weightedHeight = 0;
    int weightedSamples = 0;
    int weightedLayers = 0;

    // The count of the draws of blended surfaces in the frame. A view whose camera clears only its depth keeps the light that its blended surfaces and the effects that add light add to what lies behind it, which `additive` names as `light` names the light, through its effects, its antialiasing and its scale, in the images of each step: its blended surfaces draw it into a second color of the image of the view in a pass of their own, and without them it starts as a cleared image.
    std::size_t blendedDraws = 0;
    bool blendsAdded = false;
    bool keepsAdded = false;
    gpu::Device::Image additive;
    StepImages cleared;

    // The count of the draws of surfaces without tone mapping in the frame, which draw after every other surface of the view into an image of their own, with the frames that drew none since and the format it was made with, through the block of the view whose projection holds no jitter of the antialiasing, and the image of one sample that the output lays over the toned light of the view, empty while the view draws none.
    std::size_t untonedDraws = 0;
    graphics::RenderTarget untonedTarget;
    int untonedUnused = 0;
    gpu::Device::PixelFormat untonedFormat = gpu::Device::PixelFormat::Rgba16Float;
    ViewBlock3D steadyBlock{};
    gpu::Device::Image untoned;

    // The count of the draws of surfaces with a stencil in the frame, whether the depth of the view holds a stencil beside it, which it keeps while the view draws frame after frame, so surfaces with a stencil that come and go make no image again, the format of that depth, and the format of the depth that the image of the view was made with.
    std::size_t stencilDraws = 0;
    bool stencilDepth = false;
    gpu::Device::PixelFormat depthFormat = gpu::Device::PixelFormat::Depth32Float;
    gpu::Device::PixelFormat targetDepthFormat = gpu::Device::PixelFormat::Depth32Float;

    // The count of the draws of transmissive surfaces in the frame, whether the device lets them transmit, and the copy of the light of the view behind them, with its mip levels and a layer for each eye that the view draws.
    std::size_t transmissiveDraws = 0;
    bool transmits = false;
    graphics::GpuObject<gpu::Device::Image> lightCopy;
    int copyWidth = 0;
    int copyHeight = 0;
    int copyLevels = 0;
    int copyLayers = 0;
    gpu::Device::PixelFormat copyFormat = gpu::Device::PixelFormat::Rgba16Float;

    // The count of the draws of clouds of splats in the frame, the orders in which the clouds of the view draw, which the view leading a group camera keeps for the views of the group, and the layer that the splats of a run of clouds blend in before it covers the light of the view, of one sample and a layer for each eye that the view draws, with its image of the samples of the view, which resolves into it.
    std::size_t splatDraws = 0;
    SplatOrders3D splatOrders;
    graphics::GpuObject<gpu::Device::Image> splatLayer;
    graphics::GpuObject<gpu::Device::Image> splatSamples;
    int splatWidth = 0;
    int splatHeight = 0;
    int splatSampleCount = 0;
    int splatLayers = 0;

    // The turn of the noise of hashed alpha in the frame: below 0 for noise that stays on the surface, or from 0 to 1 for noise of the screen that turns every frame while the antialiasing of the view gathers frames.
    float alphaNoise = -1.0F;
    float exposure = 1.0F;
    graphics::RenderTarget target;
    gpu::Device::PixelFormat targetFormat = gpu::Device::PixelFormat::Rgba16Float;

    // The images of the automatic exposure of the view: the logarithm of its luminance at 64, 16 and 4 texels on a side and their average in one texel, and its exposure in stops of this frame and of the frame before, which swap every frame. A slot whose images are new takes its exposure at once.
    bool adapts = false;
    std::array<graphics::RenderTarget, 4> luminance;
    std::array<graphics::RenderTarget, 2> adapted;
    std::size_t adaptedIndex = 0;
    graphics::GpuObject<gpu::Device::Image> sampleDepth;
    bool weighted = false;
    bool transientDepth = false;

    // Whether the frame reads the samples or the depth of the image of the view after its one pass.
    bool keepsSamples = false;
    std::vector<DrawItem3D> draws;
    std::vector<MaterialPass> passes;

    // The caps that close the cuts of the clip planes through the instances of the view, and their draws, which come before those of its surfaces. Both are empty on a device without a depth that holds a stencil.
    std::vector<Cap> caps;
    std::vector<DrawItem3D> capDraws;

    // The instances at the last level of detail of their meshes that draws nothing, whose level the frame keeps as it keeps the level of every draw.
    std::vector<DrawItem3D> hiddenLevels;

    // The levels of detail that the view shows its instances and their groups at, kept for one world, and the programs that they fade through, kept while the view draws through the same ones, with the surfaces whose programs the frame looks for.
    LodLevels3D levels;
    LodLevels3D groupLevels;
    std::vector<SeenGroup> groups;

    // The levels of the blocks of each batch by the slot of its instance, the blocks that show of the batch that the view lists, the levels that it shows the blocks of every batch at one after another, with the batches they belong to, and the ranges of copies that its draws cover.
    LodLevels3D::Frame levelsFrame{};
    std::unordered_map<std::uint32_t, BlockLevels> blockLevels;
    std::vector<SeenBlock> seenBlocks;
    std::vector<std::uint8_t> shownLevels;
    std::vector<RecordStream3D::BatchRun> shownBatches;
    std::vector<DrawItem3D::CopyRange> wholeRanges;
    std::vector<DrawItem3D::CopyRange> blockRanges;
    LodPrograms3D lodPrograms;
    std::weak_ptr<RenderWorld3D> levelsWorld;
    std::uint64_t programsDigest = 0;
    std::uint64_t traitsDigest = 0;
    std::vector<AskedDraw> askedDraws;

    // The instances that stand for the others of the world in a view that prepares.
    bool prepares = false;
    std::vector<PreparedInstance> prepared;

    // The draws of a view that picks, one for each surface of its job in their order.
    bool picks = false;

    // The identity of the material whose surfaces the view leaves out, or 0 for none.
    std::uint32_t without = 0;
    std::vector<DrawItem3D> pickDraws;

    // The draws of the casters of depth and of the transparent casters of each cascade of the sun of the view, and the stream of the runs of its draws and of those casters.
    std::array<std::vector<DrawItem3D>, ShadowPlanner3D::kCascades> casters;
    std::array<std::vector<DrawItem3D>, ShadowPlanner3D::kCascades> transparentCasters;
    RecordStream3D stream;
    std::vector<LightCandidate> lightCandidates;

    // The decals that the view shows in the order they lie over each other, the count of those it left out, and the layers that some of its decals and lights ask of an instance while they leave others alone.
    std::vector<DecalCandidate> decals;
    std::size_t decalsCut = 0;
    std::uint32_t receiverLayers = 0;

    // The reflection probes and the grids of light probes that the view takes in their order, the count of those it left out, and the face of the capture of one that the view draws.
    std::vector<BoxCandidate> reflectionProbes;
    std::size_t reflectionProbesCut = 0;
    std::vector<BoxCandidate> lightProbeGrids;
    std::size_t lightProbeGridsCut = 0;
    std::optional<ProbeFace3D::Slot> probeFace;

    // The view of a baked impostor that the view draws, whose surfaces give their values in place of their light.
    std::optional<ImpostorBakes3D::Slot> impostor;

    // Whether the view sees a grid of light probes that follows its world.
    bool seesLiveProbes = false;

    // The place of the volume of voxels that the effects of the view read, and the volume as they read it once it holds light.
    std::optional<std::size_t> volume;
    std::optional<ViewEffect3D::Voxels> voxels;
    LightsBlock3D lights;
    std::optional<EnvironmentBaker3D::Bake> environment;
    math::Quat environmentRotation = math::Quat::identity();
    float ambientIntensity = 1.0F;
    std::optional<lighting3d::Fog3D> fog;

    // The volumes of fog that the view shows, and the count of those it leaves out.
    std::vector<BoxCandidate> fogVolumes;
    std::size_t fogVolumesCut = 0;

    // The spheres that the decals, the probes and the lights that need the programs of the effects of the world reach, and whether they reach every surface of the view.
    std::vector<math::Sphere3D> effectReaches;
    bool effectsReachAll = false;

    // The grid that the volumetric fog of the view gathers its light in, whether the frame fills it, and whether the view waits for its programs.
    FogGrid3D fogGrid;
    bool gathersFog = false;
    bool awaitsFog = false;

    // What the view sees of the sky: the place of its eye with the sun and the moon of its world, the share of their light that the air and the day leave the surfaces, the sharp sky of an atmosphere that its background shows, and what the clouds leave of the light of the sun and the moon. The lights of the world with the sun and the moon as the air dims them, in the place of the lights of the world while the air dims any, and the version of the lights that they were copied at. The fog and the air lie in front of the surfaces of every view but the picks and the debug views.
    SkySight3D sight;
    std::array<math::Vec3, 2> arriving{};
    std::optional<AirTables3D::Sky> sky;
    std::array<CloudLayers3D::Shadow, 2> cloudShadows{};
    bool dimsLights = false;
    bool seesAir = false;
    bool feedsWorld = false;
    bool skyFace = false;

    // The sky that the view goes on with while the shader of a new one compiles: the world and the frame that it last took a sky of, the identifier of the environment that it last showed, that environment while it stands in for the new one, and the pass that last drew its background. The view awaits a sky until its own shows whole, and tells one that its shader draws from one that still shows its cube.
    std::weak_ptr<const RenderWorld3D> skyWorld;
    std::uint64_t skyFrame = 0;
    std::optional<std::uint32_t> shownEnvironment;
    std::optional<lighting3d::Environment3D> heldEnvironment;
    std::optional<SkyShader3D::Target> skyTarget;
    int skyViews = 1;
    bool awaitsSky = false;
    bool sharpSky = false;

    // The time of the world that the shader of the sky reads, in this frame and in the one before.
    double skyTime = 0.0;
    double previousSkyTime = 0.0;
    std::vector<lighting3d::Light3D> dimmedLights;
    std::weak_ptr<const RenderWorld3D> dimmedWorld;
    std::uint64_t dimmedVersion = 0;
    std::vector<ReflectionEnvironment> reflectionEnvironments;
    std::vector<LightClusters3D::Light> clusterLights;
    LightClusters3D clusters;
    std::unique_ptr<LightCulling3D> lightCulling;

    // Whether compute programs list the lights of the clusters of this frame, which the CPU does until they compiled.
    bool culledLights = false;
    graphics::Buffer lightsBuffer;
    std::optional<LightsBlock3D> writtenLights;

    // The records of the lights the view took, with two for each of its decals after them, and those that its storage buffer or its data image holds.
    std::vector<LightRecord3D> lightRecords;
    std::vector<LightRecord3D> writtenRecords;
    bool recordsChanged = false;

    // The profiles of the lights of the world that the storage buffer of the records or the data image holds, and their samples.
    std::vector<lighting3d::LightProfile3D> writtenProfiles;
    std::vector<float> profileSamples;

    // The records and the words of the clusters, in storage buffers on the modern tier, and on the portable tier in one data image, the cells of the table of rectangle lights in its first rows, the records under them and the words under the records as the floats of their halves, whose texels `lightPixels` mirrors so that a frame writes the rows that changed in one region. The words grow to twice their rows while the lists outgrow them.
    graphics::Buffer lightRecordsBuffer;
    graphics::Buffer clusterBuffer;
    graphics::GpuObject<gpu::Device::Image> lightImage;
    std::vector<float> lightPixels;
    int clusterRows = 0;
    ShadowPlanner3D::Plan shadows;
    graphics::Buffer shadowsBuffer;
    std::optional<ShadowPlanner3D::Block> writtenShadows;
    std::size_t instances = 0;
    std::size_t culled = 0;
    std::size_t distanceCulled = 0;
    std::size_t occlusionCulled = 0;
    std::size_t lodDraws = 0;
    OcclusionBuffer3D occluders;

    // What the loop over the instances of the world does with each one, which the job system finds for every instance ahead of it, and the draws of the surfaces that hide copies of the view on the GPU, with the depth they draw.
    std::vector<Verdict> verdicts;
    std::vector<std::pair<float, std::uint32_t>> occluderShares;
    std::vector<DrawItem3D> occluderDraws;
    DepthPyramid3D pyramid;

    // Whether the GPU culls copies of the draws of the view in this frame, and whether occluders may hide them.
    bool culls = false;
    bool hides = false;
    std::size_t lightsCut = 0;
    std::size_t shadowLights = 0;
    std::size_t shadowsCut = 0;
    std::vector<std::shared_ptr<ViewEffect3D>> effects;
    std::vector<std::string_view> effectNames;
    std::shared_ptr<Registration3D<graphics::Shader>> tone;

    // The antialiasing of the view and what it reads, the jitter of the frame and of the frame before in pixels, right and down, the count of the cuts of its camera, whether the antialiasing takes the light of the view to the size of its area, the size of the light that it returns and whether the frame before returned light of the same size, the antialiasing that ran in the frame before and whether its history goes on, the images that the antialiasing may write and the image that holds the light that the later steps of the view read.
    std::shared_ptr<Antialiasing3D> antialiasing;
    Antialiasing3D::Needs antialiasingNeeds;
    bool upscales = false;
    int lightWidth = 1;
    int lightHeight = 1;
    bool lightHolds = false;
    std::weak_ptr<Antialiasing3D> smoothedBy;
    bool smooths = false;
    math::Vec2 jitter;
    math::Vec2 previousJitter;
    std::uint32_t cuts = 0;
    StepImages antialiased;
    gpu::Device::Image light;

    // The images that an antialiasing which asks for them reads of the view: the reactive mask, into which the blended surfaces draw their alpha, of the size of the view, and the colors of the view, of the size of its area.
    graphics::GpuObject<gpu::Device::Image> reactive;
    int reactiveWidth = 0;
    int reactiveHeight = 0;
    graphics::GpuObject<gpu::Device::Image> colors;
    int colorsWidth = 0;
    int colorsHeight = 0;

    // The size in pixels of the area of the view, the scale of this frame that the view draws it at, by its camera and by the dynamic resolution, its place there in the image that it draws a part of, and the images of that size that the filters of its scale write its light into before its output, one for each filter.
    int areaWidth = 1;
    int areaHeight = 1;
    float scale = 1.0F;
    ViewTile3D areaTile;
    StepImages scaled;

    // The effects that the parts of the world give the view, with the entries that name them.
    std::vector<RenderWorld3D::Part::Effect> partEffects;
    std::vector<Camera3D::PostEffect> partEntries;

    // The effects of the parts of the world and those of the lens that the view runs on its light after its exposure measured it, with the entries of the post chain of its camera that name them and give them their settings, what they read of the G-buffer, and the images that they write into in turns, with a third one where an effect of the scene or the lens has a mask, which the mix of the effect writes into. The effects of the lens of a view whose antialiasing upscales draw at the size of its area, in images of their own.
    std::vector<std::shared_ptr<PostEffect3D>> postEffects;
    std::vector<const Camera3D::PostEffect*> postEntries;
    PostEffect3D::Needs postNeeds;
    bool masksLight = false;

    // The pixel with the light of the grids of light probes at the lens, for a view with an effect that asks for it, and whether the frame drew it.
    graphics::RenderTarget eyeLight;
    bool litByProbes = false;
    StepImages post;
    StepImages lens;

    // The effects of the display and the output that the post chain names, which the view runs on colors of the size of its area in the images of half floats that they write into in turns, after it drew its output into the first one, with a third one where one of them has a mask, and as many for the added light of a view that keeps it.
    bool displays = false;
    bool runsOutput = false;
    bool masksColors = false;
    StepImages display;

    // What the effects of the view read and write, the lights with contact shadows in the order of their channels, and the G-buffer with the images of the light of the screen: two depth images that take turns, so the one of the frame before stays for the motion, the image of normals, the motion image, the light of the frame before, and the occlusion, reflections and indirect light, with their size and the count of their layers, one for each eye that the view draws.
    ViewEffect3D::Needs needs;
    ViewEffect3D::Outputs outputs;
    std::array<ViewEffect3D::ContactLight, 3> contactLights{};
    std::size_t contactCount = 0;

    // The lights that cast their shadows as volumes or onto a plane, with the stencil image that they mark their shadows in, the count of those that a device without such an image refused and the count of those past the channels that the view has left.
    std::array<ScreenShadow, 3> screenShadows{};
    std::size_t screenShadowCount = 0;
    std::size_t screenShadowsRefused = 0;
    std::size_t screenShadowsCut = 0;
    ScreenShadows3D screenStencil;

    // What the view shows in place of the light of its surfaces, the camera that it draws through then, without what changes the light after its surfaces, and the image that the values of its surfaces draw into with its size and format, or the mask of its layers.
    DebugView3D debugView = DebugView3D::None;
    Camera3D debugCamera;
    graphics::GpuObject<gpu::Device::Image> debugValues;
    SurfaceMask3D debugMask;
    int debugWidth = 0;
    int debugHeight = 0;
    gpu::Device::PixelFormat debugFormat = gpu::Device::PixelFormat::Rgba16Float;
    std::array<graphics::GpuObject<gpu::Device::Image>, 2> surfaceDepths;
    std::size_t depthIndex = 0;
    graphics::GpuObject<gpu::Device::Image> surfaceNormals;
    graphics::GpuObject<gpu::Device::Image> motion;
    graphics::GpuObject<gpu::Device::Image> previousLight;
    graphics::GpuObject<gpu::Device::Image> occlusion;
    graphics::GpuObject<gpu::Device::Image> reflections;
    graphics::GpuObject<gpu::Device::Image> indirect;
    int surfaceWidth = 0;
    int surfaceHeight = 0;
    int surfaceViews = 1;
    int surfacesUnused = 0;
    gpu::Device::PixelFormat surfaceDepthFormat = gpu::Device::PixelFormat::Depth32Float;

    // The shading rates of the tiles of the view, whether its opaque lit surfaces follow them and whether the frame measured them, so its pass takes them.
    ShadingRates3D shadingRates;
    bool coarse = false;
    bool measuredRates = false;

    // Whether the view traces paths, the place of its lights among the lists of the scene of its world, why its camera cannot trace, the image that the paths gather, and the scene whose surfaces that image shows in the stead of their draws, none while the view draws them.
    bool traces = false;
    std::size_t lightList = 0;
    std::string_view pathRefusal{};
    std::unique_ptr<PathTracer3D> tracer;
    const TraceScene3D* traced = nullptr;

    // The frame that the slot drew last, the count of the frames that the slot drew before this one, which the jitter of its antialiasing and the noise of its effects follow, the projection without the jitter of this frame and of the frame before, the matrices and the numbers of the view in the frame before, whether the slot holds that frame of the same area, and whether it drew it at the same size too, which the effects that keep images of the size of the view need, the frames in a row that drew the same camera, instances, surfaces and lights, the frames in a row of those whose effects kept their results, which the antialiasing gathers as one image, whether the antialiasing of the still view stopped settling, so it shows the image it kept and the view draws without jitter while it holds still, whether the frame jittered, and whether an effect or the antialiasing of the view still settles.
    std::uint64_t drawnFrame = 0;
    std::uint64_t slotFrame = 0;
    math::Mat4 steadyProjection;
    math::Mat4 previousSteadyProjection;
    math::Mat4 previousViewMatrix;
    math::Mat4 previousProjection;
    math::Mat4 previousViewProjection;
    math::Quat skyRotation = math::Quat::identity();
    math::Vec3 groundEye;
    std::optional<CloudLayers3D::Places> skyClouds;

    // Whether the view marches through the clouds with a body of its sky, and the images that it marches into.
    bool marchesClouds = false;
    CloudVolumes3D::Images cloudImages;

    // The arrivals of the blended instances that lie behind the clouds with a body, in this frame and in the one before, in order, and the first draw before those clouds that reads the light behind it once draws behind them ended the pass that it reads, or `kNoDraw`.
    std::vector<std::uint64_t> cloudedInstances;
    std::vector<std::uint64_t> previousClouded;
    std::size_t cloudsCopied = kNoDraw;

    ViewEffect3D::Reconstruction previousReconstruction;
    math::DVec3 origin{};
    bool continues = false;
    bool history = false;
    std::uint64_t stillFrames = 0;
    std::uint64_t settledFrames = 0;
    bool resolved = false;
    bool jittered = false;
    bool settling = false;

    // Whether the frame skipped a draw by the time the view drew, whose pipeline the device still compiled, so the view shows nothing and starts its history over.
    bool waiting = false;

    // Whether the slot showed a picture in the frame before, so a pass that its view did not draw before compiles inside the frame instead of taking the picture off the screen.
    bool shows = false;

    // The world that the slot showed, the key of the camera and the lights whose programs it draws through, the keys of those that wait for a preparation or 0, and the camera of the app with the programs of the one before it.
    std::weak_ptr<RenderWorld3D> shownWorld;
    std::uint64_t cameraKey = 0;
    std::uint64_t comingCamera = 0;
    std::uint64_t lightsKey = 0;
    std::uint64_t comingLights = 0;
    Camera3D heldCamera;

    // The lights that the view draws with, and those that left while its surfaces still draw through their programs.
    LightTraits lightTraits;
    LightTraits keptTraits;

    // Whether the view shows its world without its fog, its decals, its probes and the lights that need the same programs, since those still compile.
    bool leavesEffectsOut = false;

    // What the surfaces of a view that prepares ask of its passes besides those it draws.
    SurfaceTraits3D like;

    // What the view draws besides its matrices: the camera as the app gave it and whether it stayed from the frame before, a digest of the lights of its world, its draws and casters with their meshes, materials and textures and its effects in this frame and the frame before.
    Camera3D givenCamera;
    bool cameraKept = false;
    std::uint64_t digest = 0;
    std::uint64_t previousDigest = 0;

    // The place of the view in the image it draws a part of, the turn of the whole image into clip space, which plans the shadows of spot and point lights, its projection without a jitter, which plans those of the sun, and for a view of a capture, the number of its tile, its frames so far, the exposure it reads and whether it is the view of the whole image, which measures what every tile shares. The number is the one of its sight.
    ViewTile3D tile;
    math::Mat4 planningViewProjection;
    math::Mat4 planningProjection;
    std::uint32_t number = 0;
    std::uint64_t capture = 0;
    std::uint64_t tileFrame = 0;
    graphics::RenderTarget lockedExposure;
    bool measuresWhole = false;

    // The view that culls, chooses the lights and plans and draws the shadows of the views of its group camera, through the camera of the group and its projection, which the other views of the group take as they are, or the view itself without a group, and the render target of the capture whose depth the view writes its surfaces into.
    std::size_t leader = 0;
    bool grouped = false;
    Camera3D group;
    math::Mat4 groupProjection;
    graphics::RenderTarget depthTarget;

    // For a view of an eye of a pair whose images are the two layers of one image: the other view of the pair, and the layer of the light of the pair that the view shows while both eyes draw in one pass of two views, 0 for the first eye, which draws both into images of two layers of its own through the block of both eyes, with a second color for the light that its blended surfaces add where the view keeps it, and 1 for the second, which shows the second layer of the light of the first, or -1 while each eye draws in a pass of its own.
    std::optional<std::size_t> partner;
    int eyeLayer = -1;
    graphics::GpuObject<gpu::Device::Image> stereoColor;
    graphics::GpuObject<gpu::Device::Image> stereoDepth;
    graphics::GpuObject<gpu::Device::Image> stereoAdded;
    int stereoWidth = 0;
    int stereoHeight = 0;
    gpu::Device::PixelFormat stereoFormat = gpu::Device::PixelFormat::Rgba16Float;
    gpu::Device::PixelFormat stereoDepthFormat = gpu::Device::PixelFormat::Depth32Float;
    StereoViewBlock3D stereoBlock;

    // The count of the views of the images of the steps between the surfaces of the view and its output, its antialiasing, its effects of the lens and the display and its scale, which hold a layer for each eye of a view of two eyes, so the view makes them again when the count changes.
    int stepViews = 1;

    // The camera of the app whose anchors the view measures after its G-buffer in this frame, or null.
    const Camera3D* anchorCamera = nullptr;

    // The depth of the world that the view draws after its G-buffer in this frame for what the GPU simulates, or null.
    std::shared_ptr<SceneDepth3D> sceneDepth;

    // The outlines of the view, the draws of the outlined instances of the frame one instance each, and the style of each draw.
    Outline3D outline;

    // The debug drawing of the view in the frame, which keeps its place while the views grow, the place of its first line among the lines of the frame with their count, whether the drawing of the shadows shows them in the view, whether its lines test the depth of its G-buffer, and whether the view draws on the screen, where the labels of the drawing show.
    std::unique_ptr<DebugDraw3D> debug = std::make_unique<DebugDraw3D>();
    std::size_t debugFirst = 0;
    std::size_t debugCount = 0;
    bool showsShadows = false;
    bool debugTests = false;
    bool onScreen = false;

    // The cells that the view draws into the image that holds them, or null for every other view.
    std::shared_ptr<ViewCells3D> cells;

    // The brightest light that the output of the view reaches, the headroom of the screen for a view on the screen and 1 for every other destination, and whether the view fits its light into the gamut of a screen of Display P3 and writes it as colors of sRGB that continue below 0.
    float peak = 1.0F;
    bool wideGamut = false;
    std::vector<DrawItem3D> outlineDraws;
    std::vector<float> outlineStyles;

    // The masks of the effects of the post chain, which the first `postMaskCount` entries hold and the later ones keep for a later frame without images, and the mask of each effect of the view or `kNoMask`.
    std::vector<PostMaskPass> postMasks;
    std::size_t postMaskCount = 0;
    std::vector<std::size_t> postMaskOfEffect;

    [[nodiscard]] static std::uint64_t fold(std::uint64_t digest, std::uint64_t value) noexcept;
    [[nodiscard]] static math::Rect2D placePart(const math::Rect2D& part, const math::Rect2D& destination) noexcept;
    [[nodiscard]] static std::uint32_t getWithout(const Renderer3D::ViewOptions& options) noexcept;
    [[nodiscard]] static ViewSight3D seeEye(const Camera3D& camera, Camera3D::Eye eye, const math::Rect2D& area, math::Vec2 size, const DepthConvention3D& depth);
    [[nodiscard]] static ViewTile3D scaleTile(const ViewTile3D& tile, float scale) noexcept;
    [[nodiscard]] static std::uint64_t getEffectFrame(const ViewState3D& view) noexcept;
    [[nodiscard]] static math::Mat4 cropProjection(const math::Mat4& projection, const math::Rect2D& part, int width, int height) noexcept;

    // Takes a camera that a job keeps along with every move of the origin of its world since the job last looked, and returns how far the origin moved.
    static math::DVec3 followCamera(const RenderWorld3D& world, math::DVec3& origin, Camera3D& camera);
    [[nodiscard]] static Camera3D makeSkyCamera(const Camera3D& camera, std::size_t face);
    [[nodiscard]] static bool readsVoxels(const ViewState3D& view) noexcept;
    [[nodiscard]] static bool showsPaths(const ViewState3D& view, const DrawItem3D& draw, const Material3D& material) noexcept;
    [[nodiscard]] static bool shadesCoarsely(const ViewState3D& view, const MeshState3D& meshState, std::uint64_t bits) noexcept;
    [[nodiscard]] static math::Mat4 applyJitter(const math::Mat4& projection, math::Vec2 jitter, int width, int height) noexcept;
    [[nodiscard]] static bool drawsGBuffer(const ViewState3D& view) noexcept;
    [[nodiscard]] static const StepImages& getStageImages(const ViewState3D& view, PostEffect3D::Stage stage) noexcept;
    [[nodiscard]] static math::Vec3 getSkyIlluminance(const ViewState3D& view) noexcept;

    [[nodiscard]] static OutputSpace getOutputSpace(graphics::Texture::ColorSpace space) noexcept;
    static void takeReflectionEnvironment(ViewState3D& view, const lighting3d::Environment3D& environment);
    [[nodiscard]] static const ReflectionEnvironment* findReflectionEnvironment(const ViewState3D& view, const Material3D& material) noexcept;
    [[nodiscard]] static bool awaitsReflectionEnvironment(const ViewState3D& view, const Material3D& material) noexcept;
    [[nodiscard]] static const Camera3D& getSightCamera(const ViewState3D& view) noexcept;
    [[nodiscard]] static float getProjectionScale(const ViewState3D& view) noexcept;
    [[nodiscard]] static float getShare(const ViewState3D& view, const math::Sphere3D& bounds, float scale) noexcept;
    [[nodiscard]] static float getPixelsPerMeter(const ViewState3D& view, const math::Sphere3D& bounds) noexcept;
    [[nodiscard]] static float getLargestScale(const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept;
    [[nodiscard]] static math::Rect2D getPixelBounds(const math::Mat4& viewProjection, const math::Sphere3D& sphere, int width, int height) noexcept;
    [[nodiscard]] static bool showsBackground(const ViewState3D& view) noexcept;
    [[nodiscard]] static bool fogsBackground(const ViewState3D& view) noexcept;
    [[nodiscard]] static std::array<float, 4> getSkyTurn(const math::Quat& rotation) noexcept;
    [[nodiscard]] static std::array<float, 4> getSkyPlace(const ViewState3D& view) noexcept;
    [[nodiscard]] static math::Vec3 getGroundEye(const ViewState3D& view, const lighting3d::Environment3D::Ground& ground) noexcept;

    // Whether the background of a view is a sky that a shader draws in the view, which a blurred one and one on a ground take from their cube instead.
    [[nodiscard]] static bool showsSkyShader(const ViewState3D& view) noexcept;

    // Whether the picture of a view stays as it is, so the view waits for its own sky.
    [[nodiscard]] static bool keepsPicture(const ViewState3D& view) noexcept;

    // Whether the background of a view shows clouds, which a blurred one takes from its bake instead.
    [[nodiscard]] static bool showsClouds(const ViewState3D& view) noexcept;
    [[nodiscard]] static const std::optional<lighting3d::Environment3D>& getEnvironment(const ViewState3D& view) noexcept;

    // The environment that the app gives a view, which another one may stand in for.
    [[nodiscard]] static const std::optional<lighting3d::Environment3D>& getOwnEnvironment(const ViewState3D& view) noexcept;

    // The rotation that the world gives the environment of a view, which a camera with an environment of its own does without.
    [[nodiscard]] static math::Quat getWorldTurn(const ViewState3D& view) noexcept;

    // Where a view sees the sky of an atmosphere from. The cells of an image show models side by side, so all of them see it from the origin of their world, wherever the image has room for them.
    [[nodiscard]] static math::Vec3 getSkyEye(const ViewState3D& view) noexcept;

    // The lights of the world of a view, with the sun and the moon as the air dims them for its eye.
    [[nodiscard]] static std::span<const lighting3d::Light3D> getLights(const ViewState3D& view) noexcept;

    // Whether the light throws shadows that show in the view, through maps, volumes or onto a plane.
    [[nodiscard]] static bool throwsShadows(const ViewState3D& view, const lighting3d::Light3D& light) noexcept;

    // The frames that the images of the G-buffer, of the effects that read it and of the surfaces without tone mapping stay after the last one that drew them.
    static constexpr int kKeptSurfaceFrames = 120;
    void releaseSurfaces();
    [[nodiscard]] static std::array<float, 4> getBackgroundFit(const Camera3D::Background& background, float viewAspect) noexcept;
    [[nodiscard]] static int getViews(const ViewState3D& view) noexcept;
    [[nodiscard]] static bool isUntoned(const Material3D& material) noexcept;
    [[nodiscard]] static float getFogKind(const Material3D::Options& options) noexcept;
    [[nodiscard]] static std::uint64_t getViewBits(const ViewState3D& view) noexcept;

    // The matrix of a view without the position of its camera.
    [[nodiscard]] static math::Mat4 getTurn(const math::Mat4& viewMatrix) noexcept;

    // The rotation of the background of a view in its world, whose turn shows, or nothing for a background that stands still in the view, such as a color or a flat image.
    [[nodiscard]] static std::optional<math::Quat> getSkyRotation(const ViewState3D& view);
    [[nodiscard]] static math::Quat getStarRotation(const ViewState3D& view);
    [[nodiscard]] static const lighting3d::Environment3D::Ground* findSkyGround(const ViewState3D& view);
    [[nodiscard]] static math::Color getClearLight(const ViewState3D& view) noexcept;
};

} // namespace haylen::graphics3d
