#include "haylen/3d/graphics/Renderer3D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "3d/graphics/AirOptics3D.hpp"
#include "3d/graphics/AirTables3D.hpp"
#include "3d/graphics/AnchorProbes3D.hpp"
#include "3d/graphics/ClipCap3D.hpp"
#include "3d/graphics/ClipOwners3D.hpp"
#include "3d/graphics/DebugLines3D.hpp"
#include "3d/graphics/DecalAtlas3D.hpp"
#include "3d/graphics/Deformations3D.hpp"
#include "3d/graphics/Degradations3D.hpp"
#include "3d/graphics/DepthPyramid3D.hpp"
#include "3d/graphics/DeviceSupport3D.hpp"
#include "3d/graphics/EnvironmentBaker3D.hpp"
#include "3d/graphics/FogGrid3D.hpp"
#include "3d/graphics/ImpostorBakes3D.hpp"
#include "3d/graphics/InstanceAssembly3D.hpp"
#include "3d/graphics/InstanceAttributes3D.hpp"
#include "3d/graphics/InstanceCulling3D.hpp"
#include "3d/graphics/InstanceRecord3D.hpp"
#include "3d/graphics/LightClusters3D.hpp"
#include "3d/graphics/LightCulling3D.hpp"
#include "3d/graphics/LightLayers3D.hpp"
#include "3d/graphics/LightProbeGrids3D.hpp"
#include "3d/graphics/LightmapBakes3D.hpp"
#include "3d/graphics/LinearTints3D.hpp"
#include "3d/graphics/LiveProbes3D.hpp"
#include "3d/graphics/LodLevels3D.hpp"
#include "3d/graphics/LodPrograms3D.hpp"
#include "3d/graphics/MaterialBlocks3D.hpp"
#include "3d/graphics/MeshDeformation3D.hpp"
#include "3d/graphics/MeshEdges3D.hpp"
#include "3d/graphics/OcclusionBuffer3D.hpp"
#include "3d/graphics/Outline3D.hpp"
#include "3d/graphics/PanoramaCapture3D.hpp"
#include "3d/graphics/PathTracer3D.hpp"
#include "3d/graphics/ProbeFace3D.hpp"
#include "3d/graphics/ProbeTiles3D.hpp"
#include "3d/graphics/QualityController3D.hpp"
#include "3d/graphics/ReflectionProbes3D.hpp"
#include "3d/graphics/SceneDepthPass3D.hpp"
#include "3d/graphics/ScreenPass3D.hpp"
#include "3d/graphics/ScreenShadows3D.hpp"
#include "3d/graphics/SessionViews3D.hpp"
#include "3d/graphics/ShadingRates3D.hpp"
#include "3d/graphics/ShadowCache3D.hpp"
#include "3d/graphics/ShadowPlanner3D.hpp"
#include "3d/graphics/SkyBodies3D.hpp"
#include "3d/graphics/SkyShader3D.hpp"
#include "3d/graphics/SkySight3D.hpp"
#include "3d/graphics/SplatDrawer3D.hpp"
#include "3d/graphics/SplatKeys3D.hpp"
#include "3d/graphics/SplatOrders3D.hpp"
#include "3d/graphics/Substitutes3D.hpp"
#include "3d/graphics/SurfaceMask3D.hpp"
#include "3d/graphics/SurfaceNeeds3D.hpp"
#include "3d/graphics/WorldPattern3D.hpp"
#include "core/EmbeddedFiles.hpp"
#include "core/NameSuccession.hpp"
#include "haylen/3d/graphics/Afterimage3D.hpp"
#include "haylen/3d/graphics/AmbientOcclusion3D.hpp"
#include "haylen/3d/graphics/Ascii3D.hpp"
#include "haylen/3d/graphics/Bloom3D.hpp"
#include "haylen/3d/graphics/Blur3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/ColorLook3D.hpp"
#include "haylen/3d/graphics/ColorVision3D.hpp"
#include "haylen/3d/graphics/ContactShadows3D.hpp"
#include "haylen/3d/graphics/Crt3D.hpp"
#include "haylen/3d/graphics/DebugShapes3D.hpp"
#include "haylen/3d/graphics/DebugView3D.hpp"
#include "haylen/3d/graphics/DepthOfField3D.hpp"
#include "haylen/3d/graphics/EdgeLines3D.hpp"
#include "haylen/3d/graphics/FlashReduction3D.hpp"
#include "haylen/3d/graphics/Fxaa3D.hpp"
#include "haylen/3d/graphics/Gizmo3D.hpp"
#include "haylen/3d/graphics/Glitch3D.hpp"
#include "haylen/3d/graphics/Halftone3D.hpp"
#include "haylen/3d/graphics/Lens3D.hpp"
#include "haylen/3d/graphics/LensFlares3D.hpp"
#include "haylen/3d/graphics/LightShafts3D.hpp"
#include "haylen/3d/graphics/MaterialGraph3D.hpp"
#include "haylen/3d/graphics/Mirror3D.hpp"
#include "haylen/3d/graphics/MotionBlur3D.hpp"
#include "haylen/3d/graphics/Pixelation3D.hpp"
#include "haylen/3d/graphics/Posterize3D.hpp"
#include "haylen/3d/graphics/RadialBlur3D.hpp"
#include "haylen/3d/graphics/ScreenGlobalIllumination3D.hpp"
#include "haylen/3d/graphics/ScreenReflections3D.hpp"
#include "haylen/3d/graphics/Smaa3D.hpp"
#include "haylen/3d/graphics/SplatData3D.hpp"
#include "haylen/3d/graphics/TemporalAntialiasing3D.hpp"
#include "haylen/3d/graphics/ViewCells3D.hpp"
#include "haylen/3d/graphics/Wind3D.hpp"
#include "haylen/3d/lighting/Fog3D.hpp"
#include "haylen/3d/lighting/FogVolume3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/3d/lighting/LightProfile3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/debug/Counters.hpp"
#include "haylen/debug/DrawerProvider.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/gpu/SurfaceTurn.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/FramePass.hpp"
#include "haylen/graphics/FrameTarget.hpp"
#include "haylen/graphics/GizmoView.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/ColorSpace.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/xr/Session.hpp"
#include "math/HalfFloat.hpp"

namespace haylen::graphics3d {

// What the renderer keeps between frames and what one frame recorded.
struct Renderer3D::State {
    // The layers of an instance that takes every decal, and of a decal that every instance takes.
    static constexpr std::uint32_t kEveryLayer = std::numeric_limits<std::uint32_t>::max();

    // The queues of a view, drawn in this order: opaque surfaces, masked surfaces, the sky queue, which draws no surface of the world, blended surfaces and the surfaces of the overlay queue. The alpha mode of a material picks the first three, which also decide how the surface draws in the overlay queue.
    enum class Queue : std::uint8_t {
        Opaque,
        Mask,
        Blend,
        Overlay,
    };

    // The pass that a draw of a view draws in: the pass of the view, a pass of the blended surfaces into the light alone, or into the light and the light that the blended surfaces add, which an overlay cut by a mask never draws in, since the variants that draw into both take no mask.
    enum class DrawPass : std::uint8_t {
        View,
        Light,
        Added,
    };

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

    // What a draw shows of its material: its surface, its contour, the back faces of the mesh moved out along its normals, or its wireframe, the lines along the edges of the triangles. A cap draws in three steps, which come after one another: the faces of the body behind the plane count in the stencil where the body is solid at the plane, the face of the cap fills those pixels, and it draws once more without color to wipe what the other planes and the eyes that the cap does not face left of the count.
    enum class Part : std::uint8_t {
        Surface,
        Contour,
        Wireframe,
        CapMarks,
        CapFace,
        CapWipe,
    };

    // Some of the copies of a batch that a draw covers: the first of them among the records of the batch, or among the places of the stream for copies that lie apart in the records, with their count, 0 for every copy that draws mirrored or not as the draw does.
    struct CopyRange {
        std::uint32_t first = 0;
        std::uint32_t count = 0;
        bool listed = false;
        bool mirrored = false;

        [[nodiscard]] bool operator==(const CopyRange&) const noexcept = default;
    };

    // The records of a batch among the places of a stream: the place of the batch in its world with the first of its entries and their count.
    struct BatchRun {
        std::uint32_t place = 0;
        std::uint32_t first = 0;
        std::uint32_t count = 0;

        [[nodiscard]] bool operator==(const BatchRun&) const noexcept = default;
    };

    // The copies of a batch that cast into one tile of the shadow atlas at one level of detail, as a span of the ranges that their stream keeps.
    struct CastBlocks {
        std::uint32_t place = 0;
        std::uint32_t level = 0;
        std::uint32_t first = 0;
        std::uint32_t count = 0;
    };

    // A block of copies that a view shows at a level of detail, with the step of its change of level, as `Draw::fade` counts it.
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

    // A submesh of an instance that a view draws, with the key it sorts by, whose highest bits hold its queue, and the slot of the handle of its instance, which keeps its place in the order of draws of equal keys for as long as the instance lives. A draw of a run of instances that share the submesh, its level of detail, the mesh and the material draws every one of them, whose records lie one after another in the stream of instances of the view from the first. A draw of a pass of the views names the pass among those of its view counted from 1, and draws with the material of the pass.
    struct Draw {
        std::uint64_t key = 0;
        std::uint32_t place = 0;
        std::uint32_t submesh = 0;
        std::uint32_t level = 0;

        // The arrival of the instance in its world, which settles the order of draws of equal keys.
        std::uint64_t order = 0;
        std::uint32_t copies = 1;
        std::uint32_t first = 0;
        std::uint32_t pass = 0;

        // How many shells each copy of a surface shader that draws in shells draws, with the first of the shells of the draw in the shells of its stream, and 0 for every other material.
        std::uint32_t shells = 0;
        std::uint32_t firstShell = 0;

        Part part = Part::Surface;

        // How much of the points of the surface draw while the level of detail of its instance changes, in the steps of `LodLevels3D`: above 0 for the level that comes, below 0 for the level that leaves, whose points are the ones that the other leaves out, and 0 for a surface that draws in full.
        std::int8_t fade = 0;

        // The arguments of the draws of the meshes of one pool that share a material, which the device reads from the arguments of the stream: the first of the draws holds their count with the place of its own arguments, and each later one is joined to it, so it draws alone only in a pass that takes no indirect draws.
        std::uint32_t arguments = 0;
        std::uint32_t joined = 0;
        bool follows = false;

        // The number of the task of its stream that culls the copies of the draw on the GPU, plus 1, and 0 for a draw that draws every copy.
        std::uint32_t culling = 0;

        // The copies of its batch that the draw covers.
        CopyRange range{};

        // The number of what cuts the instance as `ClipOwners3D::getNumber` gives it, which draws of one run share, where clip planes cross the instance, so the draw takes a program that cuts, and 0 for a draw that no plane crosses.
        std::uint32_t clips = 0;

        // The place among the caps of the view of the one that a draw of a cap belongs to.
        std::uint32_t cap = 0;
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
    struct ViewPass {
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
        std::vector<Draw> draws{};
        SurfaceMask3D mask{};
    };

    // The faces that a draw of the mesh program draws, how it tests depth, as the nearest surface so far, as the depth that the surface wrote before or over everything, and how it draws the alpha of its surface, which the third number of the settings of its material block holds: as 1 for a surface that hides what lies behind it, premultiplied over what lies behind it, as the share of the samples of the pixel that it covers, against the noise of hashed alpha, and premultiplied and weighed by its distance into the images of weighted transparency.
    enum class Faces : std::uint8_t {
        Both,
        Front,
        Back,
    };

    enum class DepthTest : std::uint8_t {
        Nearer,
        Equal,
        Always,
        Exact,
    };

    // What the layers of the surfaces of a mask leave in it: the nearest surface, the sum of every surface, or the edges of the triangles of every surface, those in sight over the hidden ones.
    enum class MaskLayers : std::uint8_t {
        Nearest,
        Sum,
        Edges,
    };

    enum class AlphaDraw : std::uint8_t {
        Solid,
        Blend,
        Coverage,
        Hashed,
        Weighted,
    };

    // The render state that a material sets on its pipelines: how its blended light lays over what lies behind it, its test and bias of depth, the channels it writes and its stencil, with whether the view that it draws in holds a stencil beside its depth, whose format every pipeline of the view takes, and whether the surface shades at the rates of the tiles of its view. The equation is the one of the mode `Custom` alone, so materials that blend the same way share their pipelines, and the reference of the stencil stays out, since each draw applies its own.
    struct RenderState {
        Material3D::Blend blend = Material3D::Blend::Normal;
        Material3D::BlendEquation equation{};
        Material3D::DepthTest depthTest = Material3D::DepthTest::Nearer;
        float depthBias = 0.0F;
        float depthBiasSlope = 0.0F;
        Material3D::ColorWrite colorWrite{};
        std::optional<Material3D::Stencil> stencil{};
        bool stencilDepth = false;
        bool coarse = false;

        // Whether the draw changes the stencil alone, through both faces, and writes no color and no depth.
        bool marks = false;

        [[nodiscard]] static RenderState of(const Material3D::Options& options) noexcept {
            std::optional<Material3D::Stencil> stencil = options.stencil;
            if (stencil) {
                stencil->reference = 0;
            }

            return {
                .blend = options.blend,
                .equation = options.blend == Material3D::Blend::Custom ? options.blendEquation : Material3D::BlendEquation{},
                .depthTest = options.depthTest,
                .depthBias = options.depthBias,
                .depthBiasSlope = options.depthBiasSlope,
                .colorWrite = options.colorWrite,
                .stencil = stencil,
            };
        }

        [[nodiscard]] bool isDefault() const noexcept {
            return *this == RenderState{};
        }

        friend bool operator==(const RenderState&, const RenderState&) = default;
    };

    // A pipeline of a render state that differs from the default: the key it would take with the default and the state, by which the renderer finds the key that it hands it in its place.
    struct StateKey {
        std::uint64_t key = 0;
        RenderState state{};

        friend bool operator==(const StateKey&, const StateKey&) = default;
    };

    struct StateKeyHash {
        [[nodiscard]] std::size_t operator()(const StateKey& entry) const noexcept;
    };

    struct View;

    // A block of a surface shader that reads parameters, packed once in a frame: the shader with its version, the place of the block in it, the view whose camera gives the parameters, or none for those of the scene, whether those of the scene leave out its wind, and where its bytes start.
    struct PackedParameters {
        graphics::Shader shader;
        std::uint32_t version = 0;
        std::size_t block = 0;
        const View* view = nullptr;
        bool still = false;
        std::size_t offset = 0;
    };

    // How a draw of the mesh program meets its pass: the faces it draws, whether it writes depth, how it tests depth, how it draws its alpha, the render state of its material, and whether it draws through the projection without the jitter of the antialiasing, as the surfaces without tone mapping do.
    struct MeshState {
        Faces faces = Faces::Front;
        bool writesDepth = true;
        DepthTest depthTest = DepthTest::Nearer;
        AlphaDraw alpha = AlphaDraw::Solid;
        bool adds = false;
        RenderState render{};
        bool steady = false;
    };

    // What a surface writes into a mask: the style of its outline, or for a pick its number, the least alpha that a blended surface counts with and the texel that the draw fills.
    struct MaskInk {
        enum class Texel : std::uint8_t {
            None,
            Number,
            Distance,
        };

        float value = 0.0F;
        float minAlpha = 0.0F;
        Texel texel = Texel::None;
        MaskLayers layers = MaskLayers::Nearest;

        [[nodiscard]] bool operator==(const MaskInk&) const noexcept = default;
    };

    // What an instance takes from the lights and the decals of a view: those of its layers, and the shadows of the lights unless it receives none.
    struct Receiver {
        std::uint32_t layers;
        bool shadows;

        [[nodiscard]] bool operator==(const Receiver&) const noexcept = default;
    };

    // What the draws of a pass applied last, so each draw applies only what changed.
    struct Applied {
        gpu::Device::Pipeline pipeline{};
        gpu::Device::Bindings bindings{};
        const Material3D* material = nullptr;
        std::uint32_t version = 0;
        MaskInk ink{};
        Receiver receiver{kEveryLayer, true};
        std::int8_t fade = 0;
        std::uint32_t clips = 0;
        std::optional<std::uint8_t> stencilReference{};
    };

    // The vertex buffer of the copies of a batched instance, one record for each copy, with the identity of the instance it holds, the revision of its batch, the room it has for copies, the world matrix that each record holds, which becomes the matrix of the frame before when the copy moves, a copy of the records it holds, which leave out the hidden copies, the tints of the copies, the first texel of the attributes that those records count from, whether a compute program writes the buffer, which the app then keeps, and the generation of the blocks that the records follow, 0 for the order of the app.
    struct BatchBuffer {
        graphics::Buffer buffer;
        std::uint64_t identity = 0;
        std::size_t capacity = 0;
        std::vector<math::Mat4> transforms{};
        std::vector<InstanceRecord3D> records{};
        LinearTints3D tints{};
        float firstAttribute = 0.0F;
        bool written = false;
        std::uint32_t blocks = 0;
    };

    // The record of an instance with the shell that it draws, from 0 for the skin to 1 for the outermost, as the portable tier reads the shells of a draw.
    struct ShellRecord {
        InstanceRecord3D record{};
        float shell = 0.0F;

        [[nodiscard]] bool operator==(const ShellRecord&) const noexcept = default;
    };

    // The arguments of an indirect draw of a mesh, as every graphics API reads them.
    struct DrawArguments {
        std::uint32_t indexCount = 0;
        std::uint32_t instanceCount = 0;
        std::uint32_t firstIndex = 0;
        std::int32_t baseVertex = 0;
        std::uint32_t firstInstance = 0;

        [[nodiscard]] bool operator==(const DrawArguments&) const noexcept = default;
    };

    // The shells of the draws of surfaces that draw in shells, one after another from the skin of each copy outward: the place of the instance of each one, and its entry, whose low 24 bits hold the place of its record, in the records of its world or of its batch, and whose high 8 bits hold its shell from 0 to 255, which the modern tier reads as they are, with what the buffer holds.
    struct ShellStream {
        std::vector<std::uint32_t> places{};
        std::vector<std::uint32_t> entries{};
        std::vector<std::uint32_t> writtenEntries{};
        std::vector<ShellRecord> records{};
        graphics::Buffer buffer;
        std::size_t capacity = 0;
    };

    // The records of the faces of the caps of a view, in the order of its caps, with those that the buffer holds.
    struct CapStream {
        std::vector<InstanceRecord3D> records{};
        std::vector<InstanceRecord3D> writtenRecords{};
        graphics::Buffer buffer;
        std::size_t capacity = 0;
    };

    // A stream of the records of the runs of a list of draws, one after another, gathered from the copy of the records of a world: the places whose records the runs draw, in the order of the runs, the places and the records that the stream holds, and the revision of the records of its world that it holds. A run of copies of a batch names the records of the batch instead of places of the world. The arguments of the joined draws of the meshes of pools read the places of the runs of the stream from their first instance on.
    struct Stream {
        std::vector<std::uint32_t> runPlaces{};
        std::vector<std::uint32_t> places{};
        std::vector<BatchRun> batchRuns{};
        std::vector<BatchRun> writtenBatchRuns{};
        std::vector<InstanceRecord3D> records{};
        graphics::Buffer buffer;
        std::size_t capacity = 0;
        std::uint64_t revision = 0;

        // The blocks that cast into the tile whose casters the stream gathers, with the ranges of their copies.
        std::vector<CastBlocks> casts{};
        std::vector<CopyRange> castRanges{};
        std::vector<std::uint32_t> chosenBlocks{};
        ShellStream shells{};
        CapStream caps{};
        std::vector<DrawArguments> arguments{};
        std::vector<DrawArguments> writtenArguments{};
        graphics::Buffer argumentsBuffer;
        std::size_t argumentsCapacity = 0;
        InstanceCulling3D culling{};

        void clear() noexcept {
            runPlaces.clear();
            batchRuns.clear();
            arguments.clear();
            culling.clear();
            shells.places.clear();
            shells.entries.clear();
        }
    };

    // The vertex buffer that holds the record of every instance of a world, one at each place of the world, the buffers of the batches at the places of batched instances, whether a view of the frame draws the world and whether the instances changed in the frame. It keeps the world matrix that each record holds, which becomes the matrix of the frame before when the instance moves, and the places whose records hold a matrix of the frame before that differs from their own, which take their own as that of the frame before in the next frame. It keeps the time of the world in this frame and in the frame before, which the surface shaders read. It keeps a copy of every record, which the streams of the views gather the runs of their draws from, the revision of the records, which every write of a record moves to a number that no buffer held before, and the stream of the runs of the casters of the tiles of the shadow cache that draw the world in the frame.
    struct WorldBuffer {
        std::weak_ptr<RenderWorld3D> world;
        graphics::Buffer buffer;
        std::size_t capacity = 0;
        std::vector<InstanceRecord3D> records{};
        LinearTints3D tints{};
        std::uint64_t revision = 0;
        bool drawn = false;
        bool changed = false;
        bool tracedChanged = false;
        bool timed = false;
        double time = 0.0;
        double previousTime = 0.0;
        math::DVec3 origin{};
        std::vector<math::Mat4> transforms{};
        std::vector<std::uint64_t> identities{};
        std::vector<std::uint32_t> moved{};
        std::vector<std::uint32_t> moving{};
        std::vector<BatchBuffer> batches{};
        Deformations3D deformations{};
        InstanceAttributes3D attributes{};
        Stream shadowStream{};

        // The scene that the rays of the world meet, which lives while a view traces its paths or sees a grid of light probes that follows the world, with a number that no other scene had.
        std::unique_ptr<TraceScene3D> scene{};
        std::uint64_t sceneNumber = 0;
    };

    // A volume of fog as `haylen_fog3d` of the shader library reads it: the rows that take a point of the world into the volume, whose faces lie at 1 and -1 along each axis, its density, its anisotropy, 1 for an ellipsoid and the cells of its noise in a meter, its own light in linear light with the share of it that the environment gives, how far its fade reaches inward along each axis as a share of half its size with the strength of its noise, the place of its noise, and the share of each color of a light that it scatters.
    struct FogVolumeRecord {
        std::array<std::array<float, 4>, 3> rows{};
        std::array<float, 4> numbers{};
        std::array<float, 4> light{};
        std::array<float, 4> fade{};
        std::array<float, 4> noise{};
        std::array<float, 4> scattering{};

        [[nodiscard]] bool operator==(const FogVolumeRecord&) const noexcept = default;
    };

    // The lights block of the mesh program, laid out under the std140 rules: the position of the camera with the exposure of the view, the count of the lights without a position, which come first, and of those with one, the row of the view matrix that gives the depth of a point along the camera and the row that gives its place to the right of the camera, the settings of logarithmic depth, the numbers that give the distance of a fragment from its position with logarithmic depth, the settings of the clusters of the lights, 1 in the first number of the row of the screen when the effects of the view write the ambient occlusion, and the environment of the view: its reflection intensity, the count of the mip levels of its reflection cube less 1 and 1 when it gives ambient light, the inverse of the rotation of its sky as a quaternion, which takes a direction of the world back into its cube, with the nine spherical harmonics of the illuminance of its ambient light turned with its sky. The third number of the counts is 1 for a view of 8 bits, which keeps its light compressed, and the fourth is 1 for a view whose format holds no light below 0, whose surfaces bring their light into the gamut of sRGB before they write it. The fog of the view follows: its own light in linear light with the number of its falloff, 0 for a view without fog, its density, its height from the origin of the world, how fast it thins out above it and where it starts, the most that it hides, its share over the background, 1 over the meters from its start to its end for a linear one and the share of its light that the environment gives, the direction toward the strongest directional light of the view with the anisotropy, and the light of that light that the fog scatters with the share that it scatters of every light. The place of the grid of the fog closes the block: the cells in a pixel, 0 for a view without one, the place of the corner of the image across its columns and down its rows and the meters that it reaches, and its columns, rows and slices with the slices of each doubling of the distance. The air of the view and its volumes of fog close the block: the light of the sun that they glow around with their count, 1 in the first number of the next row for a fog of the view that shows its lights in the grid, and their records.
    struct LightsBlock {
        std::array<float, 4> eye{};
        std::array<float, 4> counts{};
        std::array<float, 4> depthRow{};
        std::array<float, 4> sideRow{};
        std::array<float, 4> logDepth{};
        std::array<float, 4> fragmentDistance{};
        std::array<float, 4> clusterTiles{};
        std::array<float, 4> clusterSlices{};
        std::array<float, 4> screen{};
        std::array<float, 4> environment{};
        std::array<float, 4> environmentTurn{};
        std::array<std::array<float, 4>, 9> irradiance{};
        std::array<float, 4> fogLight{};
        std::array<float, 4> fogNumbers{};
        std::array<float, 4> fogLimits{};
        std::array<float, 4> fogSun{};
        std::array<float, 4> fogSunLight{};
        std::array<float, 4> start{};
        std::array<float, 4> fogGrid{};
        std::array<float, 4> fogGridSize{};
        std::array<float, 4> airGas{};
        std::array<float, 4> airHaze{};
        std::array<float, 4> airHazeExtinction{};
        std::array<float, 4> airScattered{};
        std::array<std::array<float, 4>, 2> airToward{};
        std::array<std::array<float, 4>, 2> airLight{};
        std::array<float, 4> fogVolumeSun{};
        std::array<float, 4> fogVolumeNumbers{};
        std::array<FogVolumeRecord, RenderWorld3D::kMaxViewFogVolumes> fogVolumes{};

        [[nodiscard]] bool operator==(const LightsBlock&) const noexcept = default;
    };

    // The four vectors of a light that the mesh program reads, whose direction holds its type in its fourth number plus `kDetailStep` times the place of the record of its details, whose color holds the intensity of its shadows in its fourth number and whose extra holds the first tile of its shadows plus 1 in its third number and in its fourth the channel of the occlusion image of its contact shadows, stencil volumes and planar shadows plus `kSourceStep` times the radius of its source in whole millimeters. The record of the details of a light holds its specular share, the lower and upper 16 bits of its layers and the layer of its cookie in the array of the textures of the decals plus `kCookieLayers` times its fog intensity in steps of 1 over `kFogIntensitySteps`, and then the rows that take a point of the world into the space of its cookie.
    struct LightRecord {
        std::array<float, 4> position{};
        std::array<float, 4> direction{};
        std::array<float, 4> color{};
        std::array<float, 4> extra{};

        [[nodiscard]] bool operator==(const LightRecord&) const noexcept = default;
    };

    // The lines of the area that the image of a view covers: all of them, or the columns or the rows of one parity, counted from the left or the top of the display, as an eye of a stereo view takes them.
    enum class Lines : std::uint8_t {
        All,
        Columns,
        Rows,
    };

    // What a view draws through and where its image lands: the camera with the position it stands at, the eye of a stereo camera, the size of its image in pixels, its matrices, the area that its image covers, the channels of its color it writes there and the lines it covers.
    struct Sight {
        const Camera3D* camera = nullptr;
        math::Vec3 position;
        int width = 1;
        int height = 1;
        math::Mat4 viewMatrix;
        math::Mat4 projection;
        math::Rect2D area;
        gpu::Device::ColorMask channels = gpu::Device::ColorMask::All;
        Lines lines = Lines::All;
        int parity = 0;

        // The order of a view that shows one picture of its world on the screen, which the parts of the world hear.
        std::optional<int> order{};

        // The number of a view that the app draws with one eye among those of the frame, from 1, by which the surface shaders know it, or 0 for any other view.
        std::uint32_t number = 0;

        // The point that the viewer of a view of a group sees from, the middle of the views of the group, or nothing for the position of the camera.
        std::optional<math::Vec3> viewer{};

        // The eye that a view of a stereo camera shows, which takes the place of the eye of the camera.
        std::optional<Camera3D::Eye> eye{};

        // For a view of a capture: the place of the view in the whole image in pixels of its area with the number of the capture, the projection of the whole image, which plans the shadows, the number of the tile, which no view of the screen takes, its frames so far, the image of the exposure that the view of the whole image measured, and whether the view is that view of the whole image, which measures what every tile shares.
        ViewTile3D tile{};
        std::optional<math::Mat4> wholeProjection{};
        std::uint64_t capture = 0;
        std::uint64_t tileFrame = 0;
        graphics::RenderTarget lockedExposure{};
        bool measuresWhole = false;

        // Whether the view draws to compile what the world needs instead of to show it, or to find the surface under a point.
        bool prepares = false;
        bool picks = false;

        // Whether the view draws an image that the world reads, such as a sky, which no debug view takes the place of.
        bool feedsWorld = false;

        // The identity of the material whose surfaces the view leaves out, or 0 for none.
        std::uint32_t without = 0;

        // The face of the capture of a reflection probe or of a grid of light probes that the view draws.
        std::optional<ProbeFace3D::Slot> probeFace{};

        // The view of a baked impostor that the view draws.
        std::optional<ImpostorBakes3D::Slot> impostor{};

        // For a view of a group camera: the camera of the group, whose sight culls, chooses the lights and plans the shadows for every view of the group, its projection, and the index of the view that leads the group, which the view that leads it leaves empty.
        const Camera3D* group = nullptr;
        math::Mat4 groupProjection{};
        std::optional<std::size_t> leader{};

        // The cells of the image that the view draws parts of its world into, or null for a view that draws its world whole.
        std::shared_ptr<ViewCells3D> cells{};
    };

    // A capture that waits or draws: what it draws, the size of its image, the resolution scale and the reach of its tiles, the tiles of the image in pixels, the core of each tile and the part with its guard band, the tile it draws, the step it takes, whether its camera adapts its exposure, its number, the number of the tile that draws and its frames so far, the target of the tile or of the view of the whole image, the exposure that the tiles read, the image it fills, what it changed, the callback that takes the image and its owner.
    struct CaptureTile {
        math::Rect2D core{};
        math::Rect2D part{};
    };

    enum class CaptureStep : std::uint8_t {
        Measure,
        Drawing,
        Read,
        Reading,
    };

    // A sky that waits for its frame: the world it draws, the camera of its faces, the environment that takes them, the side of a face, the callback and its owner.
    struct SkyJob {
        std::shared_ptr<RenderWorld3D> world{};
        Camera3D camera{};
        math::DVec3 origin{};
        lighting3d::Environment3D environment;
        int resolution = 1;
        SkyCallback done{};
        core::Lifetime owner{};
    };

    // A preparation that waits or draws: the world and the camera whose pipelines compile, the target of its views, the number that stands for them as the tile of a capture does, the frames in a row that drew without waiting, the callback and its owner. A preparation for a change of the quality draws a view of the app again, through the sight of its group, and as the two eyes of a pair where it is one.
    struct PreparationJob {
        std::shared_ptr<RenderWorld3D> world{};
        Camera3D camera{};
        math::DVec3 origin{};
        graphics::RenderTarget target{};
        std::uint64_t number = 0;
        int ready = 0;
        PrepareCallback done{};
        core::Lifetime owner{};
        std::optional<Camera3D> group{};
        math::Mat4 groupProjection{};
        bool paired = false;
        bool forQuality = false;
    };

    // A change of the quality that waits: the quality, the callback and its owner, whether a frame named the views of the app since, and the programs of those that prepare or prepared for it.
    struct QualityChange {
        Quality3D value{};
        QualityCallback done{};
        core::Lifetime owner{};
        bool collected = false;
        std::vector<std::uint64_t> programs{};
    };

    // A surface that a pick draws: its instance, the place of the copy in its batch and its submesh.
    struct PickedSurface {
        MeshInstance3D instance{};
        std::uint32_t copy = 0;
        std::uint32_t submesh = 0;
    };

    // The steps of a pick: it draws until every pipeline it needs is ready, then waits for the read of its texels, or ends without one, with the sentence that says why it could not draw or with none where the camera shows nothing.
    enum class PickStep : std::uint8_t {
        Drawing,
        Reading,
        Ended,
    };

    // A pick that waits, draws or reads: the world, the camera without what plays no part in it, the ray through the point, the place of the pixel of the point in the whole view, whose size in pixels the camera draws it at, the least alpha of a blended surface, the number that stands for its view as the tile of a capture does, the texel of the number of the nearest surface with the one of its distance, the surfaces by their numbers, its step, the callback and its owner.
    struct PickJob {
        std::shared_ptr<RenderWorld3D> world{};
        Camera3D camera{};
        math::DVec3 origin{};
        math::Ray3D ray{};
        math::Rect2D pixel{};
        int width = 1;
        int height = 1;
        float minAlpha = 0.0F;
        std::uint64_t number = 0;
        graphics::RenderTarget texels{};
        std::vector<PickedSurface> surfaces{};
        PickStep step = PickStep::Drawing;
        std::string error{};
        PickCallback done{};
        core::Lifetime owner{};
    };

    // An instance that stands for every one of its world with the same mesh, materials, layers and shadows in a view that prepares, at one level of detail.
    struct PreparedInstance {
        std::uint32_t place = 0;
        std::uint32_t level = 0;
    };

    // What a list of the draws of an instance takes: every draw of a level, the surfaces of a level that leaves, or the surfaces whose programs a change of level waits for, which draw nothing.
    enum class Listing : std::uint8_t {
        Shown,
        Leaving,
        Asked,
    };

    // What a view shows of a group of levels of detail: its level, the step at which the whole group fades with the group around it, above 0 as it comes and below 0 as it leaves, and whether that group shows another level.
    struct SeenGroup {
        LodLevels3D::Shown shown{};
        int step = 0;
        bool hidden = false;
    };

    // How a submesh of an instance joins the draws of a view: its queue, its distance along the camera, whether the lights of the view cast shadows, what it is listed for, and the ranges of its copies that draw.
    struct Listed {
        Queue queue = Queue::Opaque;
        float distance = 0.0F;
        bool shadowed = false;
        Listing listing = Listing::Shown;
        std::span<const CopyRange> ranges;
    };

    // The slots of the uniform blocks that a program declares, one bit for each, and the bytes of its block of the draw.
    struct ProgramBlocks {
        std::uint8_t slots = 0;
        std::uint32_t drawSize = 0;
    };

    // A surface of a level of detail that fades, with the place of the level among those that the view asked for in the frame.
    struct AskedDraw {
        Draw draw{};
        std::size_t level = 0;
    };

    // The side in pixels of the target of a preparation, whose pipelines are those of a view of any size, and the frames it draws once nothing waits, the second of which runs the steps that read the frame before.
    static constexpr int kPreparedSide = 256;
    static constexpr int kPreparedFrames = 2;

    // The direction that each face of a sky looks along and its up, in the order of the faces of a cube.
    static constexpr std::array<std::pair<math::Vec3, math::Vec3>, 6> kSkyFaces{{{{1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}}, {{-1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}}, {{0.0F, 1.0F, 0.0F}, {0.0F, 0.0F, -1.0F}}, {{0.0F, -1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}}, {{0.0F, 0.0F, 1.0F}, {0.0F, 1.0F, 0.0F}}, {{0.0F, 0.0F, -1.0F}, {0.0F, 1.0F, 0.0F}}}};

    struct CaptureJob {
        std::shared_ptr<RenderWorld3D> world{};
        Camera3D camera{};
        math::DVec3 origin{};
        int width = 1;
        int height = 1;
        float scale = 1.0F;
        int reach = 0;
        std::vector<CaptureTile> tiles{};
        std::size_t tile = 0;
        CaptureStep step = CaptureStep::Drawing;
        bool adapts = false;
        std::uint64_t id = 0;
        std::uint64_t number = 0;
        std::uint64_t frames = 0;

        // The frames of the tile in which its path traced image began over.
        std::uint64_t restarts = 0;
        graphics::RenderTarget target{};
        graphics::RenderTarget exposure{};
        graphics::Image image{};
        std::vector<std::string> changes{};
        CaptureCallback done{};
        core::Lifetime owner{};

        // The time that the shader of the sky reads in every tile, since the world runs on between them.
        std::optional<double> skyTime{};
    };

    // The view block of the surface program, laid out under the std140 rules: the matrix from the world to clip space, the row that gives the depth of a point along the camera, the two numbers that turn that depth into the depth of clip space for logarithmic depth, the matrix and the row of the frame before with the size of the view in pixels, which the motion of the G-buffer reads, and its pixels in a point of the screen, which contours and sprites read, the position of the camera, the time of the world, the right axis of the camera, the time of the world in the frame before and the up axis of the camera, each vector of three numbers sharing its 16 bytes with the time after it and the up axis with the side of the plane of a planar shadow that the camera stands on, which `getPlaneSide` gives and the block of two eyes leaves at 0, since the shaders that read it draw one eye at a time.
    struct ViewBlock {
        std::array<float, 16> viewProjection{};
        std::array<float, 4> depthRow{};
        std::array<float, 4> clipDepth{};
        std::array<float, 16> previousViewProjection{};
        std::array<float, 4> previousDepthRow{};
        std::array<float, 4> pixels{};
        std::array<float, 3> eye{};
        float time = 0.0F;
        std::array<float, 3> right{};
        float previousTime = 0.0F;
        std::array<float, 4> up{};
    };

    // The view block of the surface program in a pass of two views, laid out under the std140 rules as `haylen/3d/draw3d.glsl` declares it with `HAYLEN_STEREO`: for each eye the matrix from the world to clip space and its matrix in the frame before, the rows of the depth along the eye now and in the frame before, and its position, right axis and up axis, then the numbers of logarithmic depth, the size of each eye in pixels, the times of the world, and the matrix from the world to the clip space of the group camera, whose clusters of lights both eyes read.
    struct StereoViewBlock {
        std::array<std::array<float, 16>, 2> viewProjection{};
        std::array<std::array<float, 16>, 2> previousViewProjection{};
        std::array<std::array<float, 4>, 2> depthRow{};
        std::array<std::array<float, 4>, 2> previousDepthRow{};
        std::array<std::array<float, 4>, 2> eye{};
        std::array<std::array<float, 4>, 2> right{};
        std::array<std::array<float, 4>, 2> up{};
        std::array<float, 4> clipDepth{};
        std::array<float, 4> pixels{};
        std::array<float, 4> times{};
        std::array<float, 16> groupViewProjection{};
    };

    // The view block that the masks of a view draw through: the block of the view, or the block of both eyes for the first eye of a pair that draws in one pass of two views, with the matrix from the world to clip space of the first eye, and the depth of the surfaces of the view, which tells the ones in sight.
    struct MaskView {
        ViewBlock block;
        StereoViewBlock eyes;
        bool stereo = false;
        gpu::Device::Image depth{};

        [[nodiscard]] std::span<const std::byte> getBytes() const noexcept {
            return stereo ? std::as_bytes(std::span(&eyes, 1)) : std::as_bytes(std::span(&block, 1));
        }
    };

    // Whether the contents of a shader draw the surfaces of a pass of two views, which a shader does when its variants take `stereo` and none of them writes the depth of the points that its hook moves, since that depth follows the matrix of one eye.
    struct StereoShader {
        std::weak_ptr<graphics::ShaderResource> resource;
        std::uint32_t version = 0;
        bool draws = false;
    };

    // The block of `inspect3d`, whose shader describes its numbers.
    struct DebugViewBlock {
        std::array<float, 4> settings{};
        std::array<float, 4> range{};
        std::array<float, 4> splits{};
        std::array<float, 4> size{};
        std::array<float, 4> offsets{};
        std::array<float, 4> depth{};
    };

    // A drawer of a debug drawing of the views and the link of its connection, which joins the drawings of the debug plugin under the name of its drawing and draws only into the drawing of a view of its renderer, the one that `filling` names while the drawings fill it. It leaves the drawings once it disconnects or its owner ends, and a drawer that disconnects while it draws lives until its call returns.
    struct DebugDrawerEntry final : core::Connection::Link, debug::DrawerProvider, std::enable_shared_from_this<DebugDrawerEntry> {
        State* state = nullptr;
        std::string name;
        DebugDrawer drawer;
        core::Lifetime owner;
        HaylenHandle handle = 0;
        bool blocked = false;

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return state != nullptr && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
        void draw(debug::DebugDrawClient target) override;
    };

    // A value that views take by its name, an effect or a tone mapping, and the link of its connection, which ends once the value leaves its registry.
    template <typename Value> struct Registration final : core::Connection::Link {
        using Registry = core::NameSuccession::Entries<Registration>;

        Registry* registry = nullptr;
        std::string name;
        Value value;
        core::Lifetime owner;
        std::shared_ptr<Registration> previous;
        bool blocked = false;

        void disconnect() override {
            if (Registry* const owning = std::exchange(registry, nullptr)) {
                core::NameSuccession::leave(*owning, *this);
            }
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return registry != nullptr && !owner.isEnded();
        }
        void setBlocked(bool keeps) override {
            blocked = keeps;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    using EffectEntry = Registration<std::shared_ptr<ViewEffect3D>>;
    using ToneEntry = Registration<graphics::Shader>;
    using AntialiasingEntry = Registration<std::shared_ptr<Antialiasing3D>>;
    using PostEffectEntry = Registration<std::shared_ptr<PostEffect3D>>;
    using PickSourceEntry = Registration<const PickSource*>;
    using PassEntry = Registration<PassOptions>;

    // The range of the indices of a submesh that a draw takes, inside the draw range of its mesh.
    struct IndexRange {
        std::uint32_t first = 0;
        std::uint32_t count = 0;

        // The arguments of the indirect draw of a mesh whose indices the GPU counts, or no buffer.
        gpu::Device::Buffer arguments{};
    };

    // An environment that the materials of the draws of a view reflect in place of the environment of the view, with its bake of the frame and the lights block of the view with the reflection of that environment, in a buffer of its own that the lit draws of those materials bind, and whether a draw of the frame lists it.
    struct ReflectionEnvironment {
        lighting3d::Environment3D environment;
        std::optional<EnvironmentBaker3D::Bake> bake{};
        bool listed = false;
        LightsBlock lights{};
        graphics::Buffer buffer{};
        std::optional<LightsBlock> written{};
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

    // A view of the frame, whose slot keeps its image, its list of draws and its list of lights for the views of later frames.
    struct View {
        std::shared_ptr<RenderWorld3D> world;
        Camera3D camera;
        std::size_t buffer = 0;
        math::Rect2D area;
        math::Rect2D scissor;
        gpu::Device::ColorMask channels = gpu::Device::ColorMask::All;
        Lines lines = Lines::All;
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
        math::Mat4 inverseViewProjection;
        ViewBlock block;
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

        // The count of the draws of surfaces without tone mapping in the frame, which draw after every other surface of the view into the last color of its image, through the block of the view whose projection holds no jitter of the antialiasing, and the image of one sample that the output lays over the toned light of the view, empty while the view draws none.
        std::size_t untonedDraws = 0;
        ViewBlock steadyBlock{};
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
        std::vector<Draw> draws;
        std::vector<ViewPass> passes;

        // The caps that close the cuts of the clip planes through the instances of the view, and their draws, which come before those of its surfaces. Both are empty on a device without a depth that holds a stencil.
        std::vector<Cap> caps;
        std::vector<Draw> capDraws;

        // The instances at the last level of detail of their meshes that draws nothing, whose level the frame keeps as it keeps the level of every draw.
        std::vector<Draw> hiddenLevels;

        // The levels of detail that the view shows its instances and their groups at, kept for one world, and the programs that they fade through, kept while the view draws through the same ones, with the surfaces whose programs the frame looks for.
        LodLevels3D levels;
        LodLevels3D groupLevels;
        std::vector<SeenGroup> groups;

        // The levels of the blocks of each batch by the slot of its instance, the blocks that show of the batch that the view lists, the levels that it shows the blocks of every batch at one after another, with the batches they belong to, and the ranges of copies that its draws cover.
        LodLevels3D::Frame levelsFrame{};
        std::unordered_map<std::uint32_t, BlockLevels> blockLevels;
        std::vector<SeenBlock> seenBlocks;
        std::vector<std::uint8_t> shownLevels;
        std::vector<BatchRun> shownBatches;
        std::vector<CopyRange> wholeRanges;
        std::vector<CopyRange> blockRanges;
        LodPrograms3D lodPrograms;
        std::weak_ptr<RenderWorld3D> levelsWorld;
        std::uint64_t programsDigest = 0;
        std::vector<AskedDraw> askedDraws;

        // The instances that stand for the others of the world in a view that prepares.
        bool prepares = false;
        std::vector<PreparedInstance> prepared;

        // The draws of a view that picks, one for each surface of its job in their order.
        bool picks = false;

        // The identity of the material whose surfaces the view leaves out, or 0 for none.
        std::uint32_t without = 0;
        std::vector<Draw> pickDraws;

        // The draws of the casters of depth and of the transparent casters of each cascade of the sun of the view, and the stream of the runs of its draws and of those casters.
        std::array<std::vector<Draw>, ShadowPlanner3D::kCascades> casters;
        std::array<std::vector<Draw>, ShadowPlanner3D::kCascades> transparentCasters;
        Stream stream;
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
        LightsBlock lights;
        std::optional<EnvironmentBaker3D::Bake> environment;
        math::Quat environmentRotation = math::Quat::identity();
        float ambientIntensity = 1.0F;
        std::optional<lighting3d::Fog3D> fog;

        // The volumes of fog that the view shows, and the count of those it leaves out.
        std::vector<BoxCandidate> fogVolumes;
        std::size_t fogVolumesCut = 0;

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
        std::optional<LightCulling3D> lightCulling;

        // Whether compute programs list the lights of the clusters of this frame, which the CPU does until they compiled.
        bool culledLights = false;
        graphics::Buffer lightsBuffer;
        std::optional<LightsBlock> writtenLights;

        // The records of the lights the view took, with two for each of its decals after them, and those that its storage buffer or its data image holds.
        std::vector<LightRecord> lightRecords;
        std::vector<LightRecord> writtenRecords;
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
        std::vector<Draw> occluderDraws;
        DepthPyramid3D pyramid;

        // Whether the GPU culls copies of the draws of the view in this frame, and whether occluders may hide them.
        bool culls = false;
        bool hides = false;
        std::size_t lightsCut = 0;
        std::size_t shadowLights = 0;
        std::size_t shadowsCut = 0;
        std::vector<std::shared_ptr<ViewEffect3D>> effects;
        std::vector<std::string_view> effectNames;
        std::shared_ptr<ToneEntry> tone;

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
        StereoViewBlock stereoBlock;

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
        std::vector<Draw> outlineDraws;
        std::vector<float> outlineStyles;

        // The masks of the effects of the post chain, which the first `postMaskCount` entries hold and the later ones keep for a later frame without images, and the mask of each effect of the view or `kNoMask`.
        std::vector<PostMaskPass> postMasks;
        std::size_t postMaskCount = 0;
        std::vector<std::size_t> postMaskOfEffect;
    };

    // The block of the transmission of the mesh program: the turn of the world into the clip space of the view, the row that gives the depth of a point along its camera, and the size of the view in pixels with the count of the mip levels of the copy of its light in its fourth number.
    struct TransmissionBlock {
        std::array<float, 16> viewProjection{};
        std::array<float, 4> depthRow{};
        std::array<float, 4> pixels{};
    };

    // The block of the transmission in a pass of two views, with the turn and the row of each eye.
    struct StereoTransmissionBlock {
        std::array<std::array<float, 16>, 2> viewProjection{};
        std::array<std::array<float, 4>, 2> depthRow{};
        std::array<float, 4> pixels{};
    };

    // The block of a draw of the surface program, laid out under the std140 rules: the alpha cutoff of the material, its soft distance, how the surface draws its alpha and the turn of the noise of hashed alpha, the position of the camera and the time of the world, the numbers that turn a depth of the view into a distance along its camera, in the mask of outlines the style of the outline with the share of its distance by which a surface may lie in front of it without hiding it, for a surface shader that writes its depth the rows of the matrix from the world to clip space of the pass that give the depth of the framebuffer and the w of a point, the eye of the pass with 1, or with 0 the direction that a pass of parallel rays looks along, the positions and sides of the eyes, whether the light of the material is already premultiplied, whether it shades flat, whether it dithers and whether its blend adds, and the lower and the upper 16 of the layers by which the instance takes decals, the share of the points that a changing level of detail draws, whether the instance takes the shadows of the lights, and where the patterns along the world start.
    struct DrawBlock {
        std::array<float, 4> settings{};
        std::array<float, 3> eye{};
        float time = 0.0F;
        std::array<float, 4> depth{};
        std::array<float, 4> outline{};
        std::array<float, 4> clipDepth{};
        std::array<float, 4> clipW{};
        std::array<float, 4> ray{};
        std::array<std::array<float, 4>, gpu::Device::kMultiviewViews> eyes{};
        std::array<float, 4> eyeSides{};
        std::array<float, 4> material{};
        std::array<float, 4> receiver{};
        std::array<float, 4> origin{};

        // Only the programs that cut read the clip planes with the numbers of their sets, so the block of every other program ends before them.
        std::array<std::array<float, 4>, ClipPlanes3D::kMaxPlanes> clipPlanes{};
        std::array<float, 4> clipSets{};
    };

    // The passes that a surface program draws in: the views, the G-buffer and the depth prepass, the revealage of weighted transparency, the shadow maps and the mask of outlines.
    enum class Pass : std::uint8_t {
        View,
        Additive,
        Surfaces,
        Reveal,
        Caster,
        Outline,
    };

    // Whether a surface shader of the app has a variant with the bits for a pass, which the renderer keeps, so a frame that repeats asks no shader again.
    struct KnownVariant {
        std::weak_ptr<graphics::ShaderResource> resource;
        std::uint32_t version = 0;
        std::uint64_t bits = 0;
        Pass pass = Pass::View;
        bool draws = false;
    };

    // The images that the variants of the revealage draw the alpha of a blended surface into: the revealage of weighted transparency, which multiplies what it holds by 1 minus the alpha, and the reactive mask of an antialiasing, which takes the alpha over what it holds.
    enum class Revealed : std::uint8_t {
        Revealage,
        Reactive,
    };

    // The blocks of the output program: the settings of its fragment stage, with the area that the view covers in pixels of the destination, and the turn of the pass in clip space of its vertex stage. The resolve program takes the turn block too, and the settings of its fragment stage hold the count of samples in their first number.
    // The block of the output program, whose rows `output3d.glsl` describes.
    struct OutputBlock {
        std::array<float, 4> settings{};
        std::array<float, 4> area{};
        std::array<float, 4> gradeRed{};
        std::array<float, 4> gradeGreen{};
        std::array<float, 4> gradeBlue{};
        std::array<float, 4> lift{};
        std::array<float, 4> inverseGamma{};
        std::array<float, 4> gain{};
        std::array<float, 4> lookSlope{};
        std::array<float, 4> lookPower{};
        std::array<float, 4> lut{};
        std::array<std::array<float, 4>, 3> toOutput{};
        std::array<std::array<float, 4>, 3> fromOutput{};
        std::array<float, 4> outputSpace{};
        std::array<float, 4> toneSettings{};
        std::array<float, 4> display{};
    };

    // The slope, the power and the saturation of each look of AgX, as the looks of Blender give them.
    struct AgxLookValues {
        math::Vec3 slope;
        math::Vec3 power;
        float saturation = 1.0F;
    };

    static constexpr std::array<AgxLookValues, 3> kAgxLooks{{{{1.0F, 1.0F, 1.0F}, {1.0F, 1.0F, 1.0F}, 1.0F}, {{1.0F, 1.0F, 1.0F}, {1.35F, 1.35F, 1.35F}, 1.4F}, {{1.0F, 0.9F, 0.5F}, {0.8F, 0.8F, 0.8F}, 0.8F}}};

    struct TurnBlock {
        std::array<float, 4> turn{};
    };

    struct ResolveBlock {
        std::array<float, 4> settings{};
    };

    // The block of the copies of the colors of a view whose camera runs effects of the display or the output, whose rows `present3d.glsl` describes.
    struct PresentBlock {
        std::array<float, 4> settings{};
        std::array<float, 4> area{};
        std::array<float, 4> display{};
    };

    // The block of the mix of a masked effect, whose row `mask3d.glsl` describes.
    struct MaskBlock {
        std::array<float, 4> settings{};
    };

    // The rows of one image of a scene transition of 3D, which `transition3d.glsl` describes.
    struct TransitionImageRows {
        std::array<float, 4> size{};
        std::array<float, 4> offsets{};
        std::array<float, 4> depth{};
        std::array<float, 4> range{};
    };

    // The block of a scene transition of 3D, whose rows `transition3d.glsl` describes.
    struct TransitionBlock {
        std::array<float, 4> settings{};
        std::array<float, 4> color{};
        TransitionImageRows outgoing{};
        TransitionImageRows incoming{};
    };

    // The block of an eye behind a lens of a phone viewer, whose rows `lens3d.glsl` describes.
    struct LensBlock {
        std::array<float, 4> display{};
        std::array<float, 4> image{};
        std::array<float, 4> lens{};
    };

    // An eye of the frame behind a lens of a phone viewer: its image, the half of the view that it covers, the scissor of the view, and its block.
    struct LensDraw {
        graphics::RenderTarget image{};
        math::Rect2D area;
        math::Rect2D scissor;
        LensBlock block{};
    };

    // A transition of the frame and the area of its destination that it covers.
    struct TransitionDraw {
        Transition transition;
        math::Rect2D area;
    };

    // The depth that the last 3D view of a frame wrote into a render target: the numbers that turn it into distances along the camera of that view, and the nearest and the farthest distances of the surfaces that the views of the frame drew there.
    struct TargetDepth {
        std::weak_ptr<graphics::RenderTargetResource> target;
        ViewEffect3D::Reconstruction reconstruction{};
        float nearest = 0.0F;
        float farthest = 0.0F;
    };

    // The block of the filter of the light of a view to the size of its area, whose rows `scale3d.glsl` describes.
    struct ScaleBlock {
        std::array<float, 4> settings{};
        std::array<float, 4> size{};
    };

    // The filters of the scale of a view and their programs in the shader package `scale3d`, in the order of the values, and the filters that a view runs in turn.
    enum class ScaleFilter : std::uint8_t {
        Average,
        Nearest,
        Edges,
        Sharpen,
    };

    static constexpr std::array<std::string_view, 4> kScalePrograms{"scale3d", "scale3d_nearest", "scale3d_edges", "scale3d_sharpen"};

    struct Scaling {
        std::array<ScaleFilter, 2> filters{};
        std::size_t count = 0;
    };

    // The blocks of the program of the background image, whose numbers `sky3d.glsl` describes.
    struct SkyBlock {
        std::array<float, 4> across{};
        std::array<float, 4> down{};
        std::array<float, 4> settings{};
        std::array<float, 4> pixels{};
        std::array<float, 4> stereo{};
    };

    struct SkyDepthBlock {
        std::array<float, 4> farDepth{};
    };

    struct BackgroundDepthBlock {
        SkyBlock image{};
        std::array<float, 4> depthAcross{};
        std::array<float, 4> depthDown{};
        std::array<float, 4> depthTerms{};
        std::array<float, 4> depthPlace{};
    };

    // The blocks of the background image and of its depth in a pass of two views, with the rows, the settings and the terms of each eye.
    struct SkyStereoBlock {
        std::array<std::array<float, 4>, 2> across{};
        std::array<std::array<float, 4>, 2> down{};
        std::array<std::array<float, 4>, 2> settings{};
        std::array<float, 4> pixels{};
        std::array<std::array<float, 4>, 2> stereo{};
    };

    struct BackgroundDepthStereoBlock {
        SkyStereoBlock image{};
        std::array<std::array<float, 4>, 2> depthAcross{};
        std::array<std::array<float, 4>, 2> depthDown{};
        std::array<std::array<float, 4>, 2> depthTerms{};
        std::array<float, 4> depthPlace{};
    };

    // The block of the vertex stage of the sky in a pass of two views, which also holds the matrix of each eye from the corners of its view to the near plane in the world, turned without the position of the eye.
    struct SkyStereoDepthBlock {
        std::array<float, 4> farDepth{};
        std::array<std::array<float, 16>, 2> eyeToWorld{};
    };

    // The block of the motion of the sky, whose numbers `skymotion3d.glsl` describes, and the block of a pass of two views, with the matrix of each eye.
    struct SkyMotionBlock {
        std::array<float, 4> pixels{};
        std::array<float, 16> toPrevious{};
    };

    struct SkyMotionStereoBlock {
        std::array<float, 4> pixels{};
        std::array<std::array<float, 16>, 2> toPrevious{};
    };

    struct SkyGroundMotionBlock {
        std::array<float, 4> pixels{};
        std::array<float, 4> ground{};
        std::array<float, 16> toWorld{};
        std::array<float, 16> toPrevious{};
        std::array<float, 4> eye{};
    };

    struct SkyGroundMotionStereoBlock {
        std::array<float, 4> pixels{};
        std::array<float, 4> ground{};
        std::array<std::array<float, 16>, 2> toWorld{};
        std::array<std::array<float, 16>, 2> toPrevious{};
        std::array<std::array<float, 4>, 2> eye{};
    };

    struct SkyCloudsMotionBlock {
        std::array<float, 4> pixels{};
        std::array<float, 16> toPrevious{};
        std::array<float, 16> cloudsToPrevious{};
        std::array<float, 4> cloudsSide{};
    };

    struct SkyCloudsMotionStereoBlock {
        std::array<float, 4> pixels{};
        std::array<std::array<float, 16>, 2> toPrevious{};
        std::array<std::array<float, 16>, 2> cloudsToPrevious{};
        std::array<std::array<float, 4>, 2> cloudsSide{};
    };

    // Where the frame before showed the sky of a view and its clouds, the side of the eye that the clouds lie on, 1 over it and -1 under it, and whether the frame before showed any of it elsewhere.
    struct SkyMotion {
        math::Mat4 toPrevious;
        math::Mat4 cloudsToPrevious;
        float side = 1.0F;
        bool moved = false;
    };

    // The programs of the motion of the sky: that of a sky far away, of one that lies on a ground and of one with clouds.
    enum class SkyMotionProgram : std::uint8_t {
        Far,
        Ground,
        Clouds,
    };

    // Their names, each without and with `stereo`.
    static constexpr std::array<std::string_view, 6> kSkyMotionPrograms{"skymotion3d", "skymotion3d_stereo", "skymotion3d_ground", "skymotion3d_ground_stereo", "skymotion3d_clouds", "skymotion3d_stereo_clouds"};

    // The picture that a directional light throws on the world where it has no cookie of its own, the caustics of a water or the shadow of a layer of clouds: a square that repeats over the area in meters, at a height of the world, with an offset as a share of the area, and the last row of its cookie, whose numbers `haylen_cookie_caustics` reads.
    struct LightPicture {
        graphics::Texture texture{};
        float area = 1.0F;
        float level = 0.0F;
        math::Vec2 offset{};
        std::array<float, 4> numbers{};
    };

    struct SkyEnvironmentBlock {
        std::array<float, 16> toWorld{};
        std::array<float, 4> place{};
        std::array<float, 4> settings{};
        std::array<float, 4> turn{};
    };

    struct SkyGroundBlock {
        SkyEnvironmentBlock environment{};
        std::array<float, 4> ground{};
        std::array<std::array<float, 4>, 2> eye{};
    };

    struct SkyBodiesBlock {
        SkyEnvironmentBlock environment{};
        std::array<float, 4> sky{};
        std::array<std::array<float, 4>, 2> toward{};
        std::array<std::array<float, 4>, 2> disk{};
        std::array<std::array<float, 4>, 2> slope{};
        std::array<std::array<float, 4>, 2> bend{};
        std::array<float, 4> sunward{};
        std::array<float, 4> starTurn{0.0F, 0.0F, 0.0F, 1.0F};
        std::array<float, 4> starAir{};
    };

    struct SkyPanoramaBlock {
        std::array<float, 16> toWorld{};
        std::array<float, 4> place{};
        SkyBlock image{};
        std::array<float, 4> turn{};
    };

    struct SkyPanoramaStereoBlock {
        std::array<float, 16> toWorld{};
        std::array<float, 4> place{};
        SkyStereoBlock image{};
        std::array<std::array<float, 4>, 2> turn{};
    };

    // The compute programs that cull copies, in the order of `kCullingPrograms`.
    enum class CullingProgram : std::uint8_t {
        Frustum,
        Occlusion,
        FirstLevel,
        Level,
    };

    struct SkyFogBlock {
        std::array<float, 16> toWorld{};
        std::array<float, 4> place{};
    };

    // The programs of the sky queue: the flat background image, a panorama of the background around the view, the background of the environment, the one whose sky lies on a ground, that of an environment whose sky holds the sun and the moon of the world, that of one whose clouds pass in front of them and the fog in front of the background.
    enum class SkyProgram : std::uint8_t {
        Image,
        Panorama,
        Environment,
        Ground,
        Bodies,
        CloudyBodies,
        Fog,
    };

    // The names of the programs of the sky queue, each without and with `stereo`, in the order of `SkyProgram`.
    static constexpr std::array<std::string_view, 14> kSkyPrograms{"sky3d_image", "sky3d_image_stereo", "sky3d_panorama", "sky3d_panorama_stereo", "sky3d_environment", "sky3d_environment_stereo", "sky3d_ground", "sky3d_ground_stereo", "sky3d_bodies", "sky3d_bodies_stereo", "sky3d_bodies_clouds", "sky3d_bodies_stereo_clouds", "sky3d_fog", "sky3d_fog_stereo"};

    // The blocks of the passes of the automatic exposure, whose numbers `exposure3d.glsl` describes.
    struct LuminanceBlock {
        std::array<float, 4> settings{};
    };

    struct AdaptBlock {
        std::array<float, 4> settings{};
        std::array<float, 4> target{};
    };

    // The sides of the images of the luminance of a view, each 4 times smaller than the one before.
    static constexpr std::array<int, 4> kLuminanceSides{64, 16, 4, 1};

    static_assert(sizeof(InstanceRecord3D) == kInstanceRecordSize && WrittenCopies3D::kRecordSize == kInstanceRecordSize);
    static_assert(sizeof(ShellRecord) == kInstanceRecordSize + sizeof(float));
    static_assert(sizeof(FogVolumeRecord) == kFogVolumeRecordSize && sizeof(LightsBlock) == kLightsBlockSize);

    // Every device holds at least this many bytes in a uniform block, as OpenGL ES 3.0 and WebGL2 promise.
    static constexpr std::size_t kLeastUniformBlock = 16384;
    static_assert(kLightsBlockSize <= kLeastUniformBlock);
    static_assert(sizeof(LightRecord) == kLightRecordSize);

    // The slots of the uniform blocks of the surface program and of the output program. The material blocks of a surface shader take the other slots, and the standard surface takes `kMaterialBlock`.
    static constexpr int kViewBlock = 0;
    static constexpr int kDrawBlock = 2;
    static constexpr int kMaterialBlock = 6;
    static constexpr int kExtensionsBlock = 7;
    static constexpr int kLightsBlock = 3;
    static constexpr int kShadowsBlock = 4;
    static constexpr int kTransmissionBlock = 5;

    // The uniforms of the time of the world in the view block and the draw block, which a surface shader or a raw shader reads only when its hooks move with the time.
    static constexpr std::array<std::string_view, 3> kTimeUniforms{"haylen_view_time", "haylen_view_previous_time", "haylen_draw_time"};
    static constexpr std::size_t kCopySamplerSlot = 11;

    // The texture array of the maps of a material and its sampler, which repeats, since the standard surface wraps each map by its own wrap.
    static constexpr std::size_t kMapTextureSlot = 9;
    static constexpr std::size_t kMapSamplerSlot = 7;

    // The slot of the map texture in the vertex stage of a displaced surface, which reads it through the sampler of single texels of the deformations.
    static constexpr std::size_t kDisplacementSlot = 10;
    static constexpr std::size_t kNoMask = std::numeric_limits<std::size_t>::max();

    // The entries of the frame in the upper half of their range name the transitions of the frame, in their order, and the ones below it name views.
    static constexpr std::size_t kTransitionEntry = std::numeric_limits<std::size_t>::max() / 2 + 1;

    // The entries in the upper half of those of the transitions name the eyes behind lenses of the frame, in their order.
    static constexpr std::size_t kLensEntry = kTransitionEntry + kTransitionEntry / 2;

    // The share of the depth of a scene that the soft edge of a scene transition of 3D spans.
    static constexpr float kTransitionEdge = 0.06F;

    // The angle in radians that the strongest blur of a background spreads the disks of the sun and the moon over, and the darkest share of their light that the air lets through.
    static constexpr float kBlurredDisk = 0.35F;
    static constexpr float kDarkestShare = 1e-20F;
    static constexpr std::size_t kCopySlot = 13;

    // The texture array of the decals, which a lit surface that transmits no light reads from the slot of the copy.
    static constexpr std::size_t kDecalLayersSlot = 13;
    static constexpr std::size_t kShadowSlot = 5;
    static constexpr std::size_t kLightDataSlot = 6;
    static constexpr std::size_t kLightSamplerSlot = 6;
    static constexpr std::size_t kLightLayersSlot = 7;

    // The table of the linearly transformed cosines of rectangle lights: cells across the roughness and down the angle of the view, each of eight half floats that split into a vector of each of its two layers, which take the first rows of the data image of the lights on the portable tier.
    static constexpr int kLtcSide = 64;
    static constexpr int kLtcRows = 2 * kLtcSide * kLtcSide / LightClusters3D::kWidth;

    // The pages that the light of the reflection probes and of the grids of light probes takes at most.
    static constexpr int kMaxProbePages = 8;

    // The storage slots of the records of the lights and of the words of their clusters on the modern tier, the records that a decal, a reflection probe and a grid of light probes take after those of the lights, before the records of the details of the lights that have any, and the records of a row of the data image of the lights on the portable tier, four texels each, whose rows the lighting of the shader library reads the words of the clusters under.
    static constexpr std::size_t kLightRecordsStorage = 0;
    static constexpr std::size_t kClusterWordsStorage = 1;
    static constexpr std::size_t kLtcStorage = 3;
    static constexpr std::size_t kFogStorage = 5;
    static constexpr std::size_t kLightRecordsPerRow = LightClusters3D::kWidth / 4;
    static constexpr std::size_t kLightRowFloats = static_cast<std::size_t>(LightClusters3D::kWidth) * 4;
    static constexpr std::size_t kDecalRecords = 2;
    static constexpr std::size_t kReflectionProbeRecords = 2;
    static constexpr std::size_t kLightProbeGridRecords = 2;
    static constexpr std::size_t kMaxBoxes = RenderWorld3D::kMaxViewDecals + RenderWorld3D::kMaxViewReflectionProbes + RenderWorld3D::kMaxViewLightProbeGrids;
    static constexpr std::size_t kMaxBoxRecords = RenderWorld3D::kMaxViewDecals * kDecalRecords + RenderWorld3D::kMaxViewReflectionProbes * kReflectionProbeRecords + RenderWorld3D::kMaxViewLightProbeGrids * kLightProbeGridRecords;
    static constexpr std::size_t kMaxRecords = 2 * RenderSettings3D::kMaxLights + kMaxBoxRecords;
    static constexpr int kLightRows = static_cast<int>((kMaxRecords + kLightRecordsPerRow - 1) / kLightRecordsPerRow);
    static_assert(kLightRows == 19);

    // The steps of the numbers that a record packs with the type and the channel of a light, and the largest radius of a source that it holds, in meters.
    static constexpr std::size_t kDetailStep = 8;
    static constexpr float kCookieLayers = 512.0F;
    static constexpr float kFogIntensitySteps = 256.0F;
    static constexpr int kSourceStep = 4;

    // The share of the radius of the ground of a background that its views see it from.
    static constexpr double kGroundReach = 0.98;
    static constexpr float kMaxPackedSource = 1000.0F;

    // The profiles of the lights of a view lie before its records, in the storage buffer of the records and in the rows of the data image between the table of rectangle lights and the records: each one its samples four to a vector, which the lighting of the shader library reads by the counts of its grid.
    static constexpr std::size_t kProfileVectors = lighting3d::LightProfile3D::kSampleCount / 4;
    static constexpr std::size_t kProfilesVectors = RenderWorld3D::kMaxLightProfiles * kProfileVectors;
    static constexpr int kProfileRows = static_cast<int>(kProfilesVectors / LightClusters3D::kWidth);
    static_assert(kProfileVectors == 256 && kProfileRows == 2);

    // The rows of the words of the clusters of a view whose lights, decals, reflection probes and grids of light probes each reach every cluster, which the storage buffer, or the data image with two words to a texel under the records, never outgrows.
    static constexpr std::size_t kMaxClusterWords = static_cast<std::size_t>(LightClusters3D::kTableWords) + (static_cast<std::size_t>(LightClusters3D::kCellCount) * (RenderSettings3D::kMaxLights + kMaxBoxes) + 1) / 2;
    static constexpr int kMaxClusterRows = static_cast<int>((kMaxClusterWords + LightClusters3D::kWidth - 1) / LightClusters3D::kWidth);
    static_assert(kLtcRows + kProfileRows + kLightRows + (kMaxClusterRows + 1) / 2 <= 2048);

    static constexpr std::size_t kOcclusionSlot = 8;
    static constexpr std::size_t kReflectionsSlot = 11;
    static constexpr std::size_t kIndirectSlot = 12;

    // The slot of the atlas again, whose depths the percentage-closer soft shadows read one by one, past the depth of the view that soft surfaces read. The sampler of single texels serves the light of the screen, those depths and the transmittance map, and the sampler that blends texels serves the moments.
    static constexpr std::size_t kShadowDepthsSlot = 15;

    // The slot of the reflection cube of the environment of the view, which the lit surfaces read through the sampler that blends texels and levels.
    static constexpr std::size_t kEnvironmentSlot = 16;

    // The slot of the moments of a tile of a variance filter, whose first moment the caustics of its transparent casters read as the depth behind them, which no caster reads beside the environment.
    static constexpr std::size_t kCausticsMomentsSlot = 16;
    static constexpr std::size_t kNearestSamplerSlot = 8;
    static constexpr std::size_t kLinearSamplerSlot = 9;

    static constexpr int kOutputBlock = 0;
    static constexpr int kTurnBlock = 1;
    static constexpr int kSkyEyesBlock = 2;

    // The bits of the variants of the mesh program: texture coordinates that read a base color texture, colors of the vertices, an alpha mask, the lights of the view, normals of the mesh, the other textures of a lit material, which need texture coordinates, tangents of the mesh, which only those textures read, and the shadows of the view, which only a lit surface reads.
    static constexpr std::uint32_t kTextureBit = 1;
    static constexpr std::uint32_t kColorBit = 2;
    static constexpr std::uint32_t kMaskBit = 4;
    static constexpr std::uint32_t kLitBit = 8;
    static constexpr std::uint32_t kNormalBit = 16;
    static constexpr std::uint32_t kMapsBit = 32;
    static constexpr std::uint32_t kTangentBit = 64;
    static constexpr std::uint32_t kShadowBit = 128;
    static constexpr std::uint32_t kVariantBits = 255;

    // The logarithmic depth of a view, the light of the screen that its effects write, the transmission of a surface, and the motion of its G-buffer pick programs of their own too, at bits past those of the mesh and the material, since every draw of the view shares them and the sort keys of its draws leave them out.
    static constexpr std::uint32_t kLogDepthBit = 1U << 17U;
    static constexpr std::uint32_t kOcclusionBit = 1U << 18U;
    static constexpr std::uint32_t kTransmissionBit = 1U << 19U;
    static constexpr std::uint32_t kMotionBit = 1U << 20U;

    // A soft surface, which reads the depth of the G-buffer, takes a bit past those that the count of samples of a pipeline key fills.
    static constexpr std::uint32_t kSoftBit = 1U << 26U;

    // A transparent caster writes the transmittance map through a program of its own, at a bit that only the casters take.
    static constexpr std::uint32_t kTransmittanceBit = 1U << 27U;

    // A mesh that its skin bends and a mesh that its morph targets move pick programs of their own, at bits past those of the samples and the format in the keys of the pipelines, which the sort keys of the draws leave out, since the mesh of a draw is part of its key.
    static constexpr std::uint32_t kSkinBit = 1U << 28U;
    static constexpr std::uint32_t kMorphBit = 1U << 29U;
    static constexpr std::uint32_t kDeformBits = kSkinBit | kMorphBit;

    // The filters of the shadows of a view pick programs of their own too, which only the lit surfaces of a view whose lights take the percentage-closer soft shadows or the moments of a variance filter read. Their bits lie past those of the skin and the morph targets, below the format in the keys of the pipelines.
    static constexpr std::uint32_t kPcssBit = 1U << 30U;
    static constexpr std::uint32_t kMomentsBit = 1U << 31U;

    // The extensions of a material pick programs of their own at a bit past every key of the pipelines but their own, which the views and the passes that read only the alpha of a material ask for, while the sort keys of the draws leave it out, since the material of a draw is part of its key.
    static constexpr std::uint64_t kExtensionsBit = 1ULL << 54U;

    // A standard surface that projects its textures on a mesh without texture coordinates reads them along the projection through programs of their own, at a bit past the extensions, whose variants it always takes.
    static constexpr std::uint64_t kProjectedBit = 1ULL << 55U;

    // A transparent caster that focuses the light it lets through into caustics reads the depths of its tile through programs of their own, at a bit past the projection, which only the casters take.
    static constexpr std::uint64_t kCausticsBit = 1ULL << 56U;

    // The two eyes of a view that one pass of two views draws pick programs of their own, whose vertex stages place every vertex for each eye, at a bit past the caustics, which the sort keys of the draws leave out, since every draw of the view shares it.
    static constexpr std::uint64_t kStereoBit = 1ULL << 57U;

    // A skinned or morphed caster whose positions a compute program bent reads them through programs of its own, at a bit past the two eyes, which only the casters take.
    static constexpr std::uint64_t kPreskinnedBit = 1ULL << 58U;

    // A standard surface whose displacement map moves its vertices, which every pass draws through variants of their own.
    static constexpr std::uint64_t kDisplacedBit = 1ULL << 60U;

    // The cheap models of the lights, and the standard surfaces that show a value or the sky in place of the lights, which the views draw through variants of their own. The surface of a matcap reads its picture in the slot of the metallic and roughness texture, which it never reads.
    static constexpr std::uint64_t kSimpleBit = 1ULL << 61U;
    static constexpr std::uint64_t kDisplayBit = 1ULL << 62U;

    // The bits that pick the program of the color of a surface.
    static constexpr std::uint64_t kMeshVariantBits = kVariantBits | kLogDepthBit | kOcclusionBit | kTransmissionBit | kSoftBit | kPcssBit | kMomentsBit | kDeformBits | kExtensionsBit | kProjectedBit | kStereoBit | kDisplacedBit | kSimpleBit | kDisplayBit;
    static constexpr std::size_t kMatcapSlot = 1;
    static constexpr std::size_t kNormalTextureSlot = 2;

    // A caster of a variance filter writes the moments of its depth through programs of their own, at the bit of the keys of the render states, which name no variant.
    static constexpr std::uint64_t kDepthMomentsBit = 1ULL << 63U;

    // The mirrored copies draw through pipelines of their own at a bit past the preskinned casters, whose front faces run clockwise, since their matrix turns the corners of each triangle the other way around on the screen. The programs are the same, so no variant takes the bit.
    static constexpr std::uint64_t kMirroredBit = 1ULL << 59U;

    // A contour whose mesh keeps the normals of its hard edges apart takes them from a vertex buffer of their own, at the bit of the transparent casters, since no contour casts a shadow. The programs are the same, so no variant takes the bit.
    static constexpr std::uint32_t kContourNormalsBit = kTransmittanceBit;

    // The format of the transmittance map of the shadows, which a device draws into and blends for it, as half floats that keep the depth of the nearest transparent caster in their alpha.
    static constexpr gpu::Device::PixelFormat kTransmittanceFormat = DeviceSupport3D::kTransmittanceFormat;

    // The format of the moments of the variance filters, which a device draws into and filters for them, and the blocks of the passes that keep the tiles of the atlas: the depth that a clear writes, the light of the moments that a caster writes, and the step, the radius and the first pixel of a blur.
    static constexpr gpu::Device::PixelFormat kMomentsFormat = DeviceSupport3D::kMomentsFormat;

    // The exponent that warps the depths of the exponential variance filter, as `kHaylenMomentsExponent` of `haylen/3d/lighting3d.glsl` does.
    static constexpr float kEvsmExponent = 5.54F;

    struct ClearBlock {
        std::array<float, 4> depth{};
    };

    struct MomentsBlock {
        std::array<float, 4> light{};
        std::array<float, 4> settings{};
    };

    struct CausticsBlock {
        std::array<float, 16> clip{};
        std::array<float, 16> world{};
        std::array<float, 4> depths{};
        std::array<float, 4> light{};
        std::array<float, 4> source{};
    };

    struct BlurBlock {
        std::array<float, 4> settings{};
        std::array<float, 4> origin{};
    };

    // The tiles of moments of the smallest side that fit across the layers of the light.
    static constexpr int kMomentsAcrossLayers = 64;

    // The images that the moments of a tile of one side draw into before their blur reaches the atlas of the moments: the moments with the depth of their casters, and the moments blurred across.
    struct MomentsScratch {
        graphics::GpuObject<gpu::Device::Image> moments;
        graphics::GpuObject<gpu::Device::Image> depth;
        graphics::GpuObject<gpu::Device::Image> blurred;
    };

    // The slots of the blocks of the program of the casters and of the programs of the tiles. The moments of the variance filters and the caustics of the transmittance map never meet in one caster, so they share a slot.
    static constexpr int kCasterMomentsBlock = 3;
    static constexpr int kCasterCausticsBlock = 3;
    static constexpr int kTilesBlock = 0;

    // The state of a pass that draws casters into a depth image, a tile of the atlas, the image of the moments of a tile or the depth of a render target: the format and the samples of its depth, the label of its pipelines, the view whose block the casters draw through with the matrix of the pass, so a surface shader that moves its vertices, or turns them to the camera, draws the depth of what the view sees, the stream that holds the records of their runs, the instances of the world of the view, what the pass applied last, and for the moments of a variance filter the block of their light, which the casters then write as a color.
    struct CasterPass {
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Depth32Float;
        int samples = 1;
        std::string_view label;
        const View* view = nullptr;
        const Stream* stream = nullptr;
        ViewBlock viewBlock;
        std::optional<StereoViewBlock> stereoBlock{};
        RenderWorld3D::Instances instances;
        std::optional<MomentsBlock> moments{};
        std::optional<CausticsBlock> caustics{};
        gpu::Device::Image causticsMoments{};
        float alphaNoise = -1.0F;
        bool shadows = false;
        bool transmittance = false;
        bool planar = false;

        // The position of the light with 1, or the direction that it shines along with 0, in a pass that flattens the world onto a plane, whose matrix has no inverse. The matrix of every other pass gives its eye.
        std::optional<std::array<float, 4>> ray{};
        Applied applied{};
    };

    // The bits of the pipeline bits past the variant of the program: whether back faces draw, how the mesh lays out its vertices, which attributes it has and the size of its indices.
    static constexpr std::uint64_t kLayoutBits = 0x1FF00U;

    // The place of the pipeline bits in the sort key of an opaque or a masked draw.
    static constexpr std::uint32_t kPipelineShift = 37;

    // The pipelines of the G-buffer, of the depth prepass, of the shadow maps and of the revealage live with the surface shader under keys past those of the pipelines of the views.
    static constexpr std::uint64_t kSurfaceKey = 1ULL << 40U;
    static constexpr std::uint64_t kPrepassKey = 1ULL << 41U;
    static constexpr std::uint64_t kCasterKey = 1ULL << 50U;
    static constexpr std::uint64_t kRevealKey = 1ULL << 51U;
    static constexpr std::uint64_t kOutlineKey = 1ULL << 52U;

    // The place of the use of the layers in the key of the pipeline of a mask, past its samples and the bits of its surface.
    static constexpr std::uint32_t kMaskLayersShift = 32U;

    // The tops of the scales of the debug views: the surfaces over a pixel, the lights that reach it and the pixels that it moves in a frame, and the distance in meters that stands for a far plane without an end.
    static constexpr float kDebugLayers = 8.0F;
    static constexpr float kDebugLights = 16.0F;
    static constexpr float kDebugMotion = 16.0F;
    static constexpr float kDebugFarthest = 1000.0F;

    // The pipelines of the reactive mask take the key of the revealage with a bit in the place of the state of the surfaces of a view, which no pipeline of the revealage takes, since they draw the same variants with a blend of their own.
    static constexpr std::uint64_t kReactiveKey = kRevealKey | (1ULL << 42U);

    // The pipelines of the views and of the depth prepass that draw in the pass of the blended surfaces of a view that keeps the light they add, into its light and that light, take a bit of their own past those keys.
    static constexpr std::uint64_t kAddsKey = 1ULL << 53U;

    // The pipelines of a render state that differs from the default take keys of their own, which `getStateKey` hands out, with this bit and a count below it.
    static constexpr std::uint64_t kStateKey = 1ULL << 63U;

    // The highest bit of `Draw::clips` of the draws of caps, which no number of `ClipOwners3D` reaches.
    static constexpr std::uint32_t kCapClips = 1U << 31U;

    // The places of the count of samples and of the depth format in the key of a caster pipeline, past its caster bits, so a caster draws into the atlas and into the depth of a render target through pipelines of their own.
    static constexpr std::uint32_t kCasterSamplesShift = 24U;
    static constexpr std::uint32_t kCasterFormatShift = 32U;

    // The formats of the images of weighted transparency: half floats for the sums of the light and the alpha that each surface adds, and bytes for the revealage, the product of 1 minus the alpha of every surface.
    static constexpr gpu::Device::PixelFormat kSumsFormat = DeviceSupport3D::kSumsFormat;
    static constexpr gpu::Device::PixelFormat kRevealageFormat = DeviceSupport3D::kRevealageFormat;

    // The step of the turn of the noise of hashed alpha from one frame to the next, in steps of 1 over `ViewEffect3D::kNoiseFrames`, an odd number near that count times the fraction of the golden ratio. The frames of a turn thus take each of that many evenly spaced turns once, so every pixel of a view whose antialiasing gathers those frames meets every threshold of its noise once and averages into its alpha, the first frames already spread over 0 to 1, and the frames of each offset of the jitter spread too.
    static constexpr std::uint64_t kAlphaNoiseStride = 39;

    // The features of the variants of every tone mapping in the order of `haylen/3d/output3d.glsl`: a color table, an automatic exposure, the light that the blended surfaces of a view that clears only its depth add to what lies behind it, the light of an eye of a view of two eyes, which a layer of an image of two layers holds, and the light of the surfaces without tone mapping, which the output lays over the toned light, which the bits of a variant pick in that order.
    static constexpr std::array<std::string_view, 5> kOutputFeatures{"lut", "auto", "additive", "layer", "untoned"};
    static constexpr unsigned kLayerOutput = 8;
    static constexpr unsigned kUntonedOutput = 16;
    static constexpr unsigned kOutputVariants = 1U << kOutputFeatures.size();

    // The tone mappings of the engine by their names, whose packages are the shader packages of 3D `tone3d-<name>`.
    static constexpr std::array<std::string_view, 6> kBuiltInToneMappings{"agx", "aces", "reinhard", "cineon", "neutral", "none"};

    // The vertex inputs of the surface program, by the attributes of meshes they read, and its inputs of the records of the instances, one row of four floats each and then the one float of the directory of a deformed instance.
    static constexpr std::array<std::pair<MeshData3D::Semantic, std::string_view>, 6> kInputs{{{MeshData3D::Semantic::Position, "position"}, {MeshData3D::Semantic::Normal, "normal"}, {MeshData3D::Semantic::Tangent, "tangent"}, {MeshData3D::Semantic::Uv0, "uv0"}, {MeshData3D::Semantic::Uv1, "uv1"}, {MeshData3D::Semantic::Color, "color"}}};
    static constexpr std::array<std::string_view, 8> kInstanceInputs{"haylen_instance_row0", "haylen_instance_row1", "haylen_instance_row2", "haylen_instance_tint", "haylen_previous_row0", "haylen_previous_row1", "haylen_previous_row2", "haylen_instance_custom_data"};
    static constexpr std::string_view kLinksInput = "haylen_instance_links";

    // The input of the shell of a record on the portable tier, and the bits of an entry of the shells on the modern one that hold the place of its record, above which lie the bits of its shell.
    static constexpr std::string_view kShellInput = "haylen_instance_shell";
    static constexpr unsigned kShellPlaceBits = 24;
    static constexpr std::uint32_t kLastShell = 255;

    // On the modern tier the records of the instances lie in a storage buffer, and the vertex stream of the instances holds the index of the record of each, in 32 bits.
    static constexpr std::string_view kInstanceIndexInput = "haylen_instance_index";
    static constexpr std::size_t kInstanceRecordsStorage = 2;
    static constexpr std::size_t kInstanceIndexSize = sizeof(std::uint32_t);

    // The feature of the extensions of a lit material, and the feature of the casters whose positions a compute program bent.
    static constexpr std::string_view kExtensionsFeature = "extensions";
    static constexpr std::string_view kPreskinnedFeature = "preskinned";

    // The attributes that the package of a surface tells of when its code reads them, also when no variant takes them, by their features and by their names for people.
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 2> kReadAttributes{{{"color", "vertex colors"}, {"tangent", "tangents"}}};

    // The features of the surface program that the bits of a draw ask for, in no order, since a variant takes the features in the order that its shader declares them.
    static constexpr std::array<std::pair<std::uint64_t, std::string_view>, 27> kFeatureBits{{{kDisplacedBit, "displaced"}, {kSimpleBit, "simple"}, {kDisplayBit, "display"}, {kSoftBit, "soft"}, {kProjectedBit, "projected"}, {kLitBit, "lit"}, {kExtensionsBit, kExtensionsFeature}, {kNormalBit, "normal"}, {kTangentBit, "tangent"}, {kMapsBit, "maps"}, {kTextureBit, "uv"}, {kColorBit, "color"}, {kMaskBit, "mask"}, {kShadowBit, "shadows"}, {kPcssBit, "pcss"}, {kMomentsBit, "moments"}, {kOcclusionBit, "occlusion"}, {kTransmissionBit, "transmission"}, {kMotionBit, "motion"}, {kLogDepthBit, "logdepth"}, {kSkinBit, "skin"}, {kMorphBit, "morph"}, {kTransmittanceBit, "transmittance"}, {kCausticsBit, "caustics"}, {kStereoBit, "stereo"}, {kPreskinnedBit, kPreskinnedFeature}, {kDepthMomentsBit, "depthmoments"}}};
    // The feature of a source whose hook moves the points it shows and writes their depth, which every draw of such a source asks for, of a source whose coverage hook cuts its points, which every draw asks for too, and of a source whose light hook reflects each light, which its lit draws ask for.
    static constexpr std::string_view kFragmentDepth = "fragdepth";
    static constexpr std::string_view kCoverageFeature = "coverage";
    static constexpr std::string_view kMaskFeature = "mask";
    static constexpr std::string_view kLightingFeature = "lighting";
    static constexpr std::size_t kViewDepthSlot = 14;
    static constexpr std::size_t kViewDepthSamplerSlot = 11;
    static constexpr std::size_t kViewNormalsSlot = 9;

    // The vertex buffers and attributes of a pipeline of a mesh: those of the mesh, and the stream of the records of the instances after them.
    struct VertexInputs {
        std::array<gpu::Device::VertexBufferLayout, gpu::Device::kMaxVertexBuffers> layouts{};
        std::array<gpu::Device::VertexAttribute, kInputs.size() + kInstanceInputs.size() + 3> attributes{};
        std::size_t bufferCount = 0;
        std::size_t attributeCount = 0;
    };

    // The texture slots of the textures of a lit material after its base color texture: metallic and roughness, normal, occlusion and emissive.
    static constexpr int kSurfaceTextures = 4;

    // The world buffers start with room for this many instances and double when a world outgrows them.
    static constexpr std::size_t kInitialCapacity = 64;

    // The identity of a place of a world buffer that no instance took yet.
    static constexpr std::uint64_t kNoIdentity = ~0ULL;

    // The most writes that the records of a buffer take in a frame, since every write costs the GPU a copy of its own. Changed records closer than the share of the buffer that this bound leaves between two writes join one write with the records between them.
    static constexpr std::size_t kRecordWrites = 16;

    static constexpr gpu::SurfaceTurn::Matrix kIdentity{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F};

    State(graphics::Device& graphics, core::JobSystem& workers, graphics::FrameComposer& frames, const Shaders3D& packages, const RenderSettings3D& settings);

    [[nodiscard]] static Queue getQueue(const Material3D& material) noexcept;
    [[nodiscard]] static Queue getDrawQueue(const Material3D& material) noexcept;
    [[nodiscard]] static Queue getDrawQueue(const Draw& draw) noexcept;

    // The material that a draw of a view draws with: the material of its submesh, or the material of the pass that it draws for.
    [[nodiscard]] static const Material3D& getPartedMaterial(const View& view, const RenderWorld3D::Instances& instances, const Draw& draw) noexcept;

    // What a draw of a cap draws with: the material of its face, or the one that marks its body, that of the body itself where its vertices move. The face and the wipe draw a quad of the size of the cap.
    [[nodiscard]] static bool isCap(const Draw& draw) noexcept;
    [[nodiscard]] static const Material3D& getCapMaterial(const View& view, const RenderWorld3D::Instances& instances, const Draw& draw) noexcept;
    [[nodiscard]] static const Material3D& getMarksMaterial() noexcept;
    [[nodiscard]] static RenderState getCapState(const Draw& draw) noexcept;
    [[nodiscard]] static RenderState getDrawState(const Draw& draw, const Material3D& material) noexcept;
    [[nodiscard]] const Mesh3D& getDrawMesh(const RenderWorld3D::Instances& instances, const Draw& draw) const noexcept;
    [[nodiscard]] static bool coversMask(const View& view, const RenderWorld3D::Instances& instances, const Draw& draw) noexcept;
    [[nodiscard]] static const Material3D& getDrawMaterial(const View& view, const RenderWorld3D::Instances& instances, const Draw& draw) noexcept;

    // The bits that pick the pipeline of a submesh: the variant of the program, whether back faces draw, how the mesh lays out its vertices, which attributes it has and the size of its indices.
    [[nodiscard]] static std::uint64_t getPipelineBits(const Mesh3D& mesh, const Material3D& material, bool shadowed, bool transmits) noexcept;
    [[nodiscard]] static std::uint64_t getSurfaceBits(const Mesh3D& mesh, const Material3D& material, std::uint64_t pipelineBits) noexcept;
    [[nodiscard]] static std::uint64_t getRevealBits(const Mesh3D& mesh, const Material3D& material, std::uint64_t pipelineBits) noexcept;
    [[nodiscard]] static bool readsBaseColor(std::uint64_t bits) noexcept;
    [[nodiscard]] static bool readsSurfaceTextures(std::uint64_t bits) noexcept;
    [[nodiscard]] static std::uint64_t getCasterVariant(std::uint32_t casterBits) noexcept;
    [[nodiscard]] static std::string getProgram(const graphics::Shader& shader);
    [[nodiscard]] static std::uint32_t getDeformBits(const Mesh3D& mesh) noexcept;
    [[nodiscard]] static std::uint64_t getPlainBits(const Mesh3D& mesh, const Material3D& material, bool shadowed) noexcept;
    [[nodiscard]] static std::uint64_t getMeshBits(const Mesh3D& mesh, const Material3D::Options& options) noexcept;
    [[nodiscard]] static std::optional<IndexRange> getIndexRange(const Mesh3D& mesh, const MeshData3D::Submesh& submesh) noexcept;
    [[nodiscard]] const graphics::Shader& getSurfaceShader(const Material3D& material) const noexcept;
    [[nodiscard]] static bool isMoments(lighting3d::Light3D::ShadowFilter filter) noexcept;

    // Whether the draw draws the mirrored copies of its instances, which its key tells, the bits that the draw itself gives its pipelines, for its mirrored copies and its contour, the front faces of the pipelines of a set of bits, and the first record of the copies that the draw of a batch draws.
    [[nodiscard]] static bool isMirrored(const Draw& draw) noexcept;
    [[nodiscard]] static std::uint64_t getDrawBits(const Draw& draw, const Mesh3D& mesh) noexcept;
    [[nodiscard]] static std::uint64_t getCutBits(const Draw& draw) noexcept;
    [[nodiscard]] static bool readsScreenLight(const View& view) noexcept;
    [[nodiscard]] static gpu::Device::FrontFace getFrontFace(std::uint64_t bits) noexcept;
    [[nodiscard]] static std::uint32_t getFirstCopy(const Draw& draw, const RenderWorld3D::Instances& instances) noexcept;
    [[nodiscard]] static std::uint32_t getDrawnCopies(const Draw& draw, const RenderWorld3D::Instances& instances) noexcept;

    // Binds the vertex and index buffers of the mesh, the records that the draw draws, those of its run of instances in the stream of the view, of its instance in the stream of its world or of the copies of its batch, and the deformation images of a skinned or morphed mesh, and returns how many copies the draw draws.
    [[nodiscard]] int bindMesh(gpu::Device::Bindings& bindings, const Mesh3D& mesh, const Material3D& material, const WorldBuffer& buffer, const Stream& stream, const Draw& draw, const RenderWorld3D::Instances& instances, bool joins = false) const;
    std::size_t drawRange(const Stream& stream, const Draw& draw, const IndexRange& range, int copies, bool joins);
    void drawIndices(const IndexRange& range, int copies, bool oneView) const;
    void countDraw(std::size_t triangles) noexcept;

    // Whether a view of cells draws an instance now, which has a cell that changed and is no cloud of splats, whose layer covers the whole view, and the scissor of the cell of a draw. A view without cells calls neither.
    [[nodiscard]] static bool drawsInCell(const View& view, const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept;
    void scissorCell(const View& view, const RenderWorld3D::Instances& instances, const Draw& draw);

    // Draws the output of a view of cells into the image that holds them, each changed cell inside its scissor, while the others keep their pictures. A view whose pipelines still compile leaves the cells for a later frame.
    void landCells(View& view);

    // Clears an image of cells that holds nothing yet, so it shows as transparent while nothing drew into it.
    void clearCells(ViewCells3D& cells);

    // What a cell shows of an instance, beside what its surfaces are made of, folded into its digest.
    [[nodiscard]] bool foldInstance(std::uint64_t& digest, const RenderWorld3D::Instances& instances, std::uint32_t place) const;
    [[nodiscard]] int bindInstanceIndices(gpu::Device::Bindings& bindings, std::size_t slot, const WorldBuffer& buffer, const Stream& stream, const Draw& draw, const RenderWorld3D::Instances& instances) const;

    // The name of the variant of the surface program of the shader for the bits of a draw in the pass. Throws the sentence that says to compile the shader again when it was compiled with another version of the shader library, the sentence that names the feature of 3D to declare when the variant needs one that the app did not declare in `graphics3d.features` of `haylen.json`, and, when the shader has no such variant, the sentence that names what the draw lacks for a surface of the engine, or the features to add to the lines of any other shader.
    [[nodiscard]] std::string getVariant(const graphics::Shader& shader, std::uint64_t bits, Pass pass) const;
    [[nodiscard]] std::optional<std::string> findNearestVariant(const graphics::Shader& shader, std::uint64_t bits, Pass pass, std::vector<std::string_view>& asked) const;
    [[nodiscard]] std::optional<std::string> findVariant(const graphics::Shader& shader, std::uint64_t bits, Pass pass, std::vector<std::string_view>& asked) const;
    void checkLibrary(const graphics::Shader& shader, std::string_view variant) const;
    void checkTakenFeatures(const graphics::Shader& shader, const std::vector<std::string_view>& asked) const;

    [[nodiscard]] std::array<float, 4> getRay(const std::array<float, 16>& viewProjection) const;

    // Applies the draw block and the material blocks that the program of the pipeline declares: the block of the standard surface, or the blocks that a material of a surface shader holds. A pass whose matrix has no inverse names its eye in `ray`.
    void applyMaterial(gpu::Device::Pipeline pipeline, const Material3D& material, AlphaDraw alpha, float noise, const View& view, const std::array<float, 16>& viewProjection, const ClipPlanes3D& clip, const std::array<float, 4>& outline = {}, const Receiver& receiver = {kEveryLayer, true}, const std::optional<std::array<float, 4>>& ray = std::nullopt, std::int8_t fade = 0);
    [[nodiscard]] std::span<const std::byte> packParameters(const graphics::Shader& shader, std::size_t block, const View* view, bool still);
    void forgetParameters() noexcept;
    [[nodiscard]] static bool isSoft(const Material3D& material) noexcept;
    [[nodiscard]] static bool readsTime(const Material3D& material);

    // Binds the textures that the surface shader of a material declares, each with its sampler at its slot, and the white texture for a flat texture that the material lacks.
    void bindMaterialTextures(gpu::Device::Bindings& bindings, const Material3D& material) const;
    gpu::Device::Pipeline keepPipeline(const graphics::Shader& shader, std::uint64_t key, const graphics::Shader::Program& program, graphics::GpuObject<gpu::Device::Pipeline> made);
    [[nodiscard]] static std::uint64_t makeKey(Queue queue, std::uint64_t pipeline, const Mesh3D& mesh, const Material3D& material, float distance) noexcept;
    [[nodiscard]] static bool isMasked(const Material3D::Options& options) noexcept;
    [[nodiscard]] static bool writesDepth(const Material3D::Options& options) noexcept;
    [[nodiscard]] static AlphaDraw getAlphaDraw(const Material3D::Options& options, int samples, bool clips = false) noexcept;
    [[nodiscard]] static std::uint32_t getOrderedBits(float distance) noexcept;
    [[nodiscard]] static const Material3D& getMaterial(const std::vector<Material3D>& materials, std::uint32_t slot) noexcept;
    [[nodiscard]] bool foldSurface(std::uint64_t& digest, const Mesh3D& mesh, const Material3D& material) const;

    // The surface that asks for the levels of its textures: the sphere around it, the largest scale of its instance and the submesh whose texture coordinates it reads, or none for a cap, whose coordinates count meters.
    struct TexturedSurface {
        math::Sphere3D sphere{};
        float scale = 1.0F;
        const Mesh3D* mesh = nullptr;
        std::uint32_t slot = 0;
    };

    void askLevels(const View& view, const TexturedSurface& surface, const Material3D& material) const;
    void askCutoutLevels(const Material3D& material) const;
    void gatherCasters(View& view, std::size_t tile, std::span<const ShadowPlanner3D::Caster> planned, std::vector<Draw>& casters) const;
    bool foldTexture(std::uint64_t& digest, const graphics::Texture& texture) const;
    void foldCamera(View& view) const;
    [[nodiscard]] static std::uint64_t fold(std::uint64_t digest, std::uint64_t value) noexcept;
    [[nodiscard]] static math::Rect2D placePart(const math::Rect2D& part, const math::Rect2D& destination) noexcept;
    [[nodiscard]] static float getPlaneSide(const math::Plane3D& plane, const ViewBlock& block) noexcept;
    [[nodiscard]] static float getRecordIdentity(std::uint32_t slot, std::size_t copy) noexcept;
    [[nodiscard]] static std::uint64_t getIdentity(const RenderWorld3D::Instances& instances, std::size_t place) noexcept;
    [[nodiscard]] static std::array<float, 4> getLightExtra(const RenderWorld3D& world, const lighting3d::Light3D& light) noexcept;
    [[nodiscard]] static float packProfileWidth(const math::Vec3& axis) noexcept;
    [[nodiscard]] static float packSource(float radius) noexcept;

    // The channel of the occlusion image that a light takes, or 0 for a light without one.
    [[nodiscard]] static int getChannel(const LightRecord& record) noexcept;
    static void checkCoordinates(const Mesh3D& mesh, const Material3D& material);
    void bindTexture(gpu::Device::Bindings& bindings, std::size_t slot, const graphics::Texture& texture) const;
    void bindMaps(gpu::Device::Bindings& bindings, const Material3D& material) const;

    [[nodiscard]] bool waitsForShaders();
    [[nodiscard]] bool waitsForPipeline(gpu::Device::Pipeline pipeline);
    [[nodiscard]] bool waitsForCaster(gpu::Device::Pipeline pipeline, std::uint32_t casterBits);
    void loadShaders();
    void loadLtcTable();
    [[nodiscard]] math::Rect2D getDestination(std::size_t destination) const;
    [[nodiscard]] std::size_t addView(const std::shared_ptr<RenderWorld3D>& world, const Sight& sight, const math::Rect2D& destination, int samples, gpu::Device::PixelFormat format);
    // Where a view of a camera lands in the destination: the area that its viewport covers, its size in whole pixels, and the format and the samples of its image.
    struct Placement {
        math::Rect2D area;
        math::Vec2 size;
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;
        int samples = 1;
    };

    [[nodiscard]] std::optional<Placement> placeView(const Camera3D& camera, const math::Rect2D& destination);
    [[nodiscard]] static std::uint32_t getWithout(const ViewOptions& options) noexcept;
    [[nodiscard]] static Sight seeEye(const Camera3D& camera, Camera3D::Eye eye, const math::Rect2D& area, math::Vec2 size, const DepthConvention3D& depth);
    [[nodiscard]] static float findScale(const Camera3D& camera, int height) noexcept;
    [[nodiscard]] static int scaleSide(int side, float scale) noexcept;
    [[nodiscard]] static ViewTile3D scaleTile(const ViewTile3D& tile, float scale) noexcept;
    [[nodiscard]] static std::uint64_t getEffectFrame(const View& view) noexcept;
    [[nodiscard]] std::pair<gpu::Device::PixelFormat, int> checkCamera(const Camera3D& camera);
    [[nodiscard]] static math::Mat4 cropProjection(const math::Mat4& projection, const math::Rect2D& part, int width, int height) noexcept;
    [[nodiscard]] std::vector<std::string> describeCapture(const CaptureJob& job, const Camera3D& camera) const;
    static void planCapture(CaptureJob& job, int tileSize);
    void drawCapture(CaptureJob& job, graphics::FrameSource& source);

    // Takes a camera that a job keeps along with every move of the origin of its world since the job last looked, and returns how far the origin moved.
    static math::DVec3 followOrigin(const RenderWorld3D& world, math::DVec3& origin, Camera3D& camera);
    void readCapture(CaptureJob& job);
    void finishCaptureFrame(View& view);
    void finishPreparedFrame(const View& view);

    // The quality that the shadows of a view are planned with, which is the one that waits for a view that prepares.
    [[nodiscard]] const Quality3D& getPlannedQuality(const View& view) const noexcept;
    void prepareQuality();
    void finishQualityChange();
    void startAdaptation();
    void takeAdaptation();
    void noteUses() noexcept;
    [[nodiscard]] ShadowPlanner3D::Shares getShadowShares(const View& view) const noexcept;
    void drawSky(SkyJob& job, graphics::FrameSource& source);
    void drawPreparation(PreparationJob& job, graphics::FrameSource& source);
    void drawPreparations(graphics::FrameSource& source);
    void drawPicks(graphics::FrameSource& source);
    void drawPick(PickJob& job, graphics::FrameSource& source);
    static void followOrigin(PickJob& job);
    void collectPicked(View& view);
    // Adds the draws of one surface of an instance, one for each copy of a batch that the point may lie on, or those of a cap, which draw together for each copy. The first draw names the instance and its copies.
    void addPicked(View& view, PickJob& job, std::span<const Draw> draws, const RenderWorld3D::Instances& instances, const math::Frustum3D& frustum);
    void collectPickedCaps(View& view, PickJob& job, const RenderWorld3D::Instances& instances, const math::Frustum3D& frustum);
    void preparePickImages();
    void renderPick(View& view);
    void drawPickPass(const View& view, const PickJob& job, const MaskView& mask, std::span<const Draw> draws, std::size_t first, bool clears);
    void answerPick(std::uint64_t number, const std::optional<graphics::Device::TargetLight>& texels, const std::string& error);
    [[nodiscard]] static std::uint32_t readPickTexel(const graphics::Device::TargetLight& texels, std::size_t texel) noexcept;
    [[nodiscard]] static Camera3D makePickCamera(const Camera3D& camera, std::uint32_t layers);
    void drawNextSky(graphics::FrameSource& source);
    void drawNextCapture(graphics::FrameSource& source);
    [[nodiscard]] bool isWaiting(const View& view, std::size_t before) const noexcept;
    void renderView(View& view);
    void renderPreparation(View& view);
    [[nodiscard]] static Camera3D makeSkyCamera(const Camera3D& camera, std::size_t face);
    void forgetImages();
    void claimBuffer(View& view);
    void chooseSceneDepths();
    void prepareTarget(View& view);
    void measureSurfaces(View& view);
    void prepareSurfaces(View& view);
    static void releaseSteps(View& view);
    void choosePaths(View& view, const Sight& sight);
    void updateScenes();
    void planPaths(View& view, const WorldBuffer& buffer);
    void drawPaths(const View& view, Applied& applied);
    [[nodiscard]] static bool showsPaths(const View& view, const Draw& draw, const Material3D& material) noexcept;
    void prepareShadingRates(View& view);
    void measureShadingRates(View& view);
    void planFog(View& view);
    [[nodiscard]] static float getFogVolumesReach(const View& view);
    [[nodiscard]] static FogGrid3D::Eye makeFogEye(const View& view) noexcept;
    void fillFog(const View& view);
    void bindLights(gpu::Device::Bindings& bindings, const View& view, const graphics::Buffer& lights) const;
    [[nodiscard]] gpu::Device::Buffer getFogCells(const View& view) const noexcept;
    [[nodiscard]] static bool shadesCoarsely(const View& view, const MeshState& meshState, std::uint64_t bits) noexcept;
    [[nodiscard]] graphics::GpuObject<gpu::Device::Image> makeStepImage(const View& view, int width, int height, gpu::Device::PixelFormat format, std::string_view label);
    void checkEffects(const Camera3D& camera) const;
    void findEffects(View& view);
    [[nodiscard]] ViewEffect3D::Support measureEffect(const ViewEffect3D& effect) const;
    [[nodiscard]] PostEffect3D::Support measurePostEffect(const PostEffect3D& effect) const;
    [[nodiscard]] Antialiasing3D::Support measureAntialiasing(const Antialiasing3D& antialiasing) const;
    void checkAntialiasing(const Camera3D& camera) const;
    [[nodiscard]] bool gathersSamples(const Camera3D& camera) const;
    void findAntialiasing(View& view, const Camera3D& camera);
    void noteSupport(Degradation3D::Kind kind, std::string_view subject, std::string_view name, bool runs, std::string_view reason);
    [[nodiscard]] static math::Mat4 applyJitter(const math::Mat4& projection, math::Vec2 jitter, int width, int height) noexcept;
    [[nodiscard]] static bool drawsGBuffer(const View& view) noexcept;
    void prepareAntialiasing(View& view);
    void prepareFrameData(View& view);
    [[nodiscard]] gpu::Device::Image getAutoExposure(const View& view) const;
    void antialias(View& view);
    [[nodiscard]] static Scaling planScaling(const View& view);
    void rescale(View& view);
    [[nodiscard]] gpu::Device::Image drawScale(const View& view, ScaleFilter filter, gpu::Device::Image source, gpu::Device::Image target, const ScaleBlock& block, std::string_view label);
    void checkPostEffects(const Camera3D& camera) const;
    void findPostEffects(View& view, const RenderWorld3D::View& shown);
    void addPostEffect(View& view, const Camera3D::PostEffect& effect, const std::shared_ptr<PostEffect3D>& value);
    void preparePostEffects(View& view);
    bool keepStepImages(const View& view, StepImages& images, const StepImages::Shape& asked, std::string_view label, std::string_view addedLabel = {});
    [[nodiscard]] static const StepImages& getStageImages(const View& view, PostEffect3D::Stage stage) noexcept;
    void runPostEffects(View& view, PostEffect3D::Stage stage);
    [[nodiscard]] static math::Vec3 getSkyIlluminance(const View& view) noexcept;
    void drawDisplay(View& view);
    void keepColors(const View& view);
    void drawOutput(const View& view, const graphics::FramePass& pass, bool over, const TurnBlock& turn);
    void presentColors(const View& view, const graphics::FramePass& pass, bool over, const TurnBlock& turn);
    [[nodiscard]] gpu::Device::Bindings makeOutputBindings(const View& view);
    void preparePresentShader();
    [[nodiscard]] gpu::Device::Pipeline getPresentPipeline(const graphics::FramePass& pass, bool over, bool adds, bool layer, gpu::Device::ColorMask channels);
    void checkToneMapping(const Camera3D& camera) const;

    // Offers the instances of a view on the screen to the picking: the nearest one under the point of a pick and the selected one.
    void offerPicks(const RenderWorld3D& world, const Camera3D& camera, int order);
    void offerPick(const RenderWorld3D& world, MeshInstance3D instance, const graphics::GizmoView& view, const debug::Picking::Depth& rank, std::optional<float> distance);

    // Adds a value to a registry under a name that no connected value holds, and returns the connection that removes it. A name whose value ended with its owner goes to the new value.
    template <typename Value> static core::Connection connect(typename Registration<Value>::Registry& registry, std::string name, Value value, core::Lifetime owner, std::string_view kind);

    // The rows of the matrix that takes light from the primaries of sRGB to those of an output color space and back, with the weights of the luminance of that space.
    struct OutputSpace {
        math::Mat3 toOutput;
        math::Mat3 fromOutput;
        math::Vec3 luminance;
    };

    [[nodiscard]] static OutputSpace getOutputSpace(graphics::Texture::ColorSpace space) noexcept;
    void cull(View& view) const;
    void showBlocks(View& view, const RenderWorld3D::Instances& instances, std::uint32_t place, bool shadowed, int groupStep) const;
    [[nodiscard]] LodLevels3D::Shown showBlockLevel(View& view, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t block, bool shadowed, bool holds) const;
    void listBlocks(View& view, const RenderWorld3D::Instances& instances, std::uint32_t place, bool shadowed) const;
    [[nodiscard]] LodLevels3D::Shown showLevel(View& view, const RenderWorld3D::Instances& instances, std::uint32_t place, bool shadowed, bool holds) const;
    [[nodiscard]] static std::uint32_t pickLevel(const View& view, const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept;
    [[nodiscard]] static LodLevels3D::Instance getLevelsInstance(const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept;
    void showGroups(View& view, const RenderWorld3D::Instances& instances, bool shadowed) const;
    [[nodiscard]] static std::uint32_t pickGroupLevel(const View& view, std::uint32_t slot) noexcept;
    [[nodiscard]] static std::optional<int> getMemberStep(const View& view, std::uint32_t group, std::uint32_t level) noexcept;
    LodPrograms3D::Readiness askGroup(View& view, const RenderWorld3D::Instances& instances, std::uint32_t slot, std::uint32_t level, bool shadowed) const;
    void beginLevels(View& view) const;
    [[nodiscard]] static bool changesLevels(const View& view) noexcept;
    LodPrograms3D::Readiness askLevel(View& view, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t level, bool shadowed) const;
    void answerLevels(View& view);
    [[nodiscard]] std::uint64_t foldPrograms(const View& view) const;

    // Lists the draws of an instance, and returns whether any of its surfaces draws, which the clip planes may all cut away.
    bool listInstance(View& view, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t level, bool shadowed, Listing listing = Listing::Shown, int step = 0, std::span<const CopyRange> ranges = {}) const;

    // Lists the draws of a submesh, and returns what the clip planes do to it.
    ClipPlanes3D::Side listSubmesh(View& view, const Draw& draw, const RenderWorld3D::Instances& instances, const Material3D& material, const Listed& listed) const;
    void listCaps(View& view, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t level, std::uint32_t capped, std::span<const CopyRange> ranges) const;
    static void listCapDraws(View& view, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t level, std::span<const CopyRange> ranges, bool wipes);
    void prepareCaps(View& view);
    void writeCapQuads();
    void writeCaps(View& view, const WorldBuffer& buffer);
    void listParts(View& view, Draw draw, const RenderWorld3D::Instances& instances, const Material3D& material, const Listed& listed) const;
    void listSurface(View& view, Draw draw, const RenderWorld3D::Instances& instances, const Material3D& material, Listing listing, std::span<const CopyRange> ranges) const;
    void listPrepared(View& view, const RenderWorld3D::Instances& instances, bool shadowed) const;
    void takePasses(View& view) const;
    void listDraw(View& view, const Draw& draw, const RenderWorld3D::Instances& instances, const Material3D& material, std::span<const CopyRange> ranges) const;
    static void listContour(View& view, const Draw& draw, std::span<const CopyRange> ranges);
    void listWireframe(View& view, const Draw& draw, const RenderWorld3D::Instances& instances, const Material3D& material, Queue queue, float distance, std::span<const CopyRange> ranges) const;
    static void takeWhole(std::vector<CopyRange>& ranges, const RenderWorld3D::Instances& instances, std::uint32_t place);
    void takeBlocks(Stream& stream, const RenderWorld3D::Instances& instances, std::uint32_t place, std::vector<CopyRange>& ranges) const;
    static void listShortRanges(Stream& stream, std::uint32_t place, std::vector<CopyRange>& ranges, std::size_t first, std::size_t most);
    void prepareLines(const View& view) const;
    static void takeReflectionEnvironment(View& view, const lighting3d::Environment3D& environment);
    void prepareReflectionEnvironments(View& view);
    [[nodiscard]] bool writeReflectionEnvironments(View& view);
    [[nodiscard]] static const ReflectionEnvironment* findReflectionEnvironment(const View& view, const Material3D& material) noexcept;
    void follow(View& view, const View& leader) const;
    [[nodiscard]] static const Camera3D& getSightCamera(const View& view) noexcept;

    // The planes that cut a draw of a view, and what they do to an instance in its views and in its shadows.
    [[nodiscard]] static ClipPlanes3D getDrawClip(const View& view, const RenderWorld3D::Instances& instances, const Draw& draw, const Material3D& material);
    [[nodiscard]] static ClipPlanes3D::Side getClipSide(const ClipPlanes3D& clip, const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept;
    [[nodiscard]] static ClipPlanes3D::Side getCasterSide(const RenderWorld3D::Instances& instances, std::uint32_t place, const Material3D& material);
    [[nodiscard]] const Stream& getStream(const View& view) const noexcept;
    void drawOccluders(View& view) const;
    [[nodiscard]] bool isOccluded(const View& view, const RenderWorld3D::Instances& instances, std::uint32_t place, const math::Sphere3D& drawn) const noexcept;
    [[nodiscard]] math::Sphere3D getDrawnBounds(const View& view, const RenderWorld3D::Instances& instances, std::uint32_t place, const math::Mat4& viewProjection) const noexcept;
    void classify(View& view, const RenderWorld3D::Instances& instances) const;
    [[nodiscard]] static float getProjectionScale(const View& view) noexcept;
    [[nodiscard]] static float getShare(const View& view, const math::Sphere3D& bounds, float scale) noexcept;
    [[nodiscard]] static float getPixelsPerMeter(const View& view, const math::Sphere3D& bounds) noexcept;
    [[nodiscard]] static float getLargestScale(const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept;
    [[nodiscard]] static bool cullsCopies(const gpu::Device::Capabilities& capabilities) noexcept;
    [[nodiscard]] bool hidesCopies(const View& view) const noexcept;
    void collectOccluders(View& view, const RenderWorld3D::Instances& instances) const;
    void askCulling(View& view, const RenderWorld3D::Instances& instances) const;
    void prepareCulling();
    void listCulling(View& view) const;
    [[nodiscard]] static std::uint32_t getCullingCopies(const Draw& draw, const RenderWorld3D::Instances& instances);
    static void cullDraw(Draw& draw, Stream& stream, const RenderWorld3D::Instances& instances, std::span<const math::Plane3D> planes, InstanceCulling3D::Test test, bool casts);
    void writeCulling(View& view);
    [[nodiscard]] bool isCullingReady(InstanceCulling3D::Test test) const;
    [[nodiscard]] gpu::Device::Pipeline getCullingPipeline(CullingProgram program) const;
    void cullCopies(View& view);
    void drawPyramid(View& view);
    static void keepLevels(View& view);
    void orderSplats();
    [[nodiscard]] static bool isCloud(const RenderWorld3D::Instances& instances, const Draw& draw) noexcept;
    [[nodiscard]] static std::uint64_t getInstanceKey(const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept;
    [[nodiscard]] static std::size_t findCloudsEnd(const View& view, const RenderWorld3D::Instances& instances, std::size_t first);
    void prepareSplats(View& view);
    void drawSplats(const View& view, std::size_t first, std::size_t end);
    void drawCloud(const View& view, const Draw& draw, const SplatDrawer3D::Look& look, SplatDrawer3D::Part part, const SplatDrawer3D::Target& target);
    void laySplats(const View& view, SplatData3D::ColorSpace colorSpace, bool adds);
    [[nodiscard]] SplatDrawer3D::Look getSplatLook(const View& view) const;
    static void sortDraws(std::vector<Draw>& draws);
    void addCaster(std::vector<Draw>& casters, Stream& stream, const ShadowPlanner3D::Caster& caster, const math::Frustum3D& frustum, const RenderWorld3D::Instances& instances) const;
    void joinRuns(std::vector<Draw>& draws, Stream& stream, const RenderWorld3D::Instances& instances, bool casters, std::uint32_t receiverLayers = 0, bool apart = false) const;
    static void joinPools(std::vector<Draw>& draws, Stream& stream, const RenderWorld3D::Instances& instances, bool casters, std::uint32_t receiverLayers);
    [[nodiscard]] static bool isPooled(const Draw& draw, const RenderWorld3D::Instances& instances, bool casters);
    [[nodiscard]] static bool sharesPool(const Draw& draw, const Draw& first, const RenderWorld3D::Instances& instances, std::uint32_t receiverLayers);
    [[nodiscard]] static std::uint32_t getMaterialId(const Draw& draw, const RenderWorld3D::Instances& instances);
    void writeArguments(Stream& stream);
    [[nodiscard]] static bool sharesDraw(const Draw& draw, const Draw& run, const RenderWorld3D::Instances& instances, std::uint32_t receiverLayers) noexcept;
    [[nodiscard]] static Receiver getReceiver(const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t receiverLayers) noexcept;
    void writeStream(Stream& stream, const WorldBuffer& buffer);
    void writeStreamIndices(Stream& stream);
    static void addShells(Draw& draw, std::span<const Draw> members, Stream& stream, const RenderWorld3D::Instances& instances);
    void writeShells(ShellStream& stream, const WorldBuffer& buffer, const RenderWorld3D::Instances& instances);
    void bindShells(gpu::Device::Bindings& bindings, std::size_t slot, const WorldBuffer& buffer, const Stream& stream, const Draw& draw, const RenderWorld3D::Instances& instances) const;
    void chooseLights(View& view) const;
    void writeFog(View& view, std::size_t globals) const;
    static void writeFogOptions(View& view);
    static void writeFogVolumes(View& view);
    [[nodiscard]] static FogVolumeRecord makeFogVolumeRecord(const lighting3d::FogVolume3D& volume, bool surrounded, double time) noexcept;
    static void writeAir(View& view);
    void chooseDecals(View& view) const;
    static void writeDecal(const RenderWorld3D::DecalOptions& decal, float share, std::span<LightRecord, kDecalRecords> records) noexcept;
    void requestDecalLayers(View& view);
    // The boxes that a probe or a grid lights, each larger than the one before it, and how far each one reaches from its position.
    [[nodiscard]] int getBoxLevels(const lighting3d::LightProbeGrid3D& grid) const noexcept;
    [[nodiscard]] int getBoxLevels(const lighting3d::ReflectionProbe3D& probe) const noexcept;
    [[nodiscard]] static float getBoxReach(const lighting3d::LightProbeGrid3D& grid, int level) noexcept;
    [[nodiscard]] static float getBoxReach(const lighting3d::ReflectionProbe3D& probe, int level) noexcept;
    template <typename Held, typename Options> [[nodiscard]] std::size_t chooseBoxes(View& view, std::span<const Held> held, Options Held::* options, std::size_t most, std::vector<BoxCandidate>& chosen) const;
    void chooseProbes(View& view) const;
    void chooseFogVolumes(View& view) const;
    [[nodiscard]] static LightRecord makeBoxRecord(math::Vec3 position, const math::Quat& rotation, math::Vec3 size, float blendDistance) noexcept;
    static void writeReflectionProbe(const lighting3d::ReflectionProbe3D& probe, const ReflectionProbes3D::Light& light, std::span<LightRecord, kReflectionProbeRecords> records) noexcept;
    static void writeLightProbeGrid(const lighting3d::LightProbeGrid3D& grid, const LightProbeGrids3D::Light& light, std::span<LightRecord, kLightProbeGridRecords> records) noexcept;
    void requestProbes(View& view);
    void drawProbes(graphics::FrameSource& source, bool whole);
    void drawProbeFace(const ProbeFace3D& face, graphics::FrameSource& source);
    void renderProbeFace(View& view);

    // Runs the drawing with the entries that it adds going into the target. The capture closes when the drawing throws too, so what the frame draws after a view that failed lands where it belongs.
    template <typename Work> void captureInto(const graphics::RenderTarget& target, math::Color clear, const Work& work);

    // Throws the sentence that says why the views of an impostor cannot draw the model: a material that blends, or a feature or a variant of a shader that the app leaves out.
    void checkImpostor(const Mesh3D& mesh, const std::vector<Material3D>& materials) const;
    void drawImpostors(graphics::FrameSource& source);
    void renderImpostor(View& view);
    void requestCookieLayers(View& view);

    // The details of a light, or nothing for a light whose highlights and layers are those of any light and that has no cookie.
    [[nodiscard]] static std::optional<LightRecord> getLightDetails(const lighting3d::Light3D& light, const std::optional<LightPicture>& picture) noexcept;

    // The picture that a light of a view throws, by its place among the lights of the world, or nothing.
    [[nodiscard]] static std::optional<LightPicture> findLightPicture(const View& view, std::uint32_t place);

    // The caustics of the world that a light shines through, or null for one that casts a cookie of its own, that comes from no direction or that comes from the side or from below.
    [[nodiscard]] static const RenderWorld3D::Caustics* findCaustics(const RenderWorld3D& world, const lighting3d::Light3D& light) noexcept;
    void writeLights(View& view, std::size_t taken) const;
    void planShadows(View& view, std::size_t taken) const;
    void placeDepth(View& view) const;
    void prepareLightCulling(View& view);
    void buildClusters(View& view, std::size_t globals, std::size_t taken) const;
    void prepareLightBuffers(View& view);
    void prepareClusters(View& view);
    [[nodiscard]] int writeLightRecords(View& view);
    void writeLightProfiles(View& view);
    [[nodiscard]] int writeClusterHalves(View& view, int rows);
    void cacheShadows();
    void resizeShadows();
    void prepareShadows();
    void prepareShadowLayers();
    void noteShadows();
    [[nodiscard]] std::size_t countCaustics(const ShadowPlanner3D::Tile& tile, const RenderWorld3D::Instances& instances) const;
    void writeInstances(WorldBuffer& buffer, RenderWorld3D& world);
    static void followOrigin(WorldBuffer& buffer, const RenderWorld3D& world);
    void writeAllInstances(WorldBuffer& buffer, const RenderWorld3D& world);
    void writeLinks(WorldBuffer& buffer, const RenderWorld3D& world);
    template <typename Record> void writeRecords(const graphics::Buffer& buffer, std::span<const Record> records);
    void collectChangedRecords(WorldBuffer& buffer, const RenderWorld3D& world);
    void assembleRecords(WorldBuffer& buffer, const RenderWorld3D::Instances& instances);
    [[nodiscard]] static std::uint32_t getBlocksGeneration(const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept;
    [[nodiscard]] static std::vector<std::uint32_t> findReordered(const WorldBuffer& buffer, const RenderWorld3D& world);
    void assignRecords(const RenderWorld3D::Instances& instances, std::uint32_t place);
    [[nodiscard]] bool writeBatch(WorldBuffer& buffer, const RenderWorld3D::Instances& instances, std::uint32_t place);
    [[nodiscard]] graphics::Buffer::Options getRecordOptions(std::string_view label) const noexcept;
    void reserveIndices(std::size_t count);
    void preskinCasters();
    void drawShadows(View& view);
    void drawCascades(const View& leader);
    void drawLocalShadows();
    [[nodiscard]] bool keepsTile(std::size_t index, std::size_t before);
    void drawCasters(const ShadowPlanner3D::Tile& tile, std::span<const Draw> casters, const View& view, const Stream& stream, bool moments);
    void drawCaster(CasterPass& pass, const Draw& caster);
    [[nodiscard]] std::uint32_t getCasterBits(const CasterPass& pass, const Mesh3D& mesh, const Material3D& material, bool clips) const noexcept;
    void prepareCaster(const CasterPass& pass, const Draw& caster);
    void prepareCasters(const View& view);
    void drawTransmittance(const ShadowPlanner3D::Tile& tile, std::span<const Draw> casters, const View& view, const Stream& stream);
    void drawMomentsTransmittance(const ShadowPlanner3D::Tile& tile, std::span<const Draw> casters, const View& view, const Stream& stream);
    [[nodiscard]] CausticsBlock makeCausticsBlock(const ShadowPlanner3D::Tile& tile) const;
    [[nodiscard]] static bool focusesCaustics(const Material3D& material) noexcept;
    [[nodiscard]] static bool takesPreskinned(std::uint32_t casterBits) noexcept;
    void drawCascadeTransmittance(const View& leader);
    [[nodiscard]] static AlphaDraw getCasterAlphaDraw(const Material3D::Options& options, bool transmittance) noexcept;
    void clearTile(const math::Rect2D& pixels);
    void drawMoments(const ShadowPlanner3D::Tile& tile, std::span<const Draw> casters, const View& view, const Stream& stream);
    void blurMoments(gpu::Device::Image source, gpu::Device::Image destination, int layer, const math::Rect2D& pixels, const std::array<float, 4>& settings, std::array<float, 2> origin);
    [[nodiscard]] MomentsScratch& getMomentsScratch(int size);
    [[nodiscard]] gpu::Device::Pipeline getTilesPipeline(bool blur);
    [[nodiscard]] gpu::Device::Pipeline getWhitePipeline();
    void drawSurfaces(View& view);
    void drawDepthSurfaces(const View& view, Queue last, std::uint64_t passBits, bool prepass, bool pathsOnly = false);
    void drawDepthSurface(const View& view, const Draw& draw, std::uint64_t passBits, bool prepass, bool adds, Applied& applied);

    // Notes that a view follows the motion of the mesh of the draw, and returns the bit of the variant that shows the motion of its vertices, or 0 for a mesh whose vertices stand still, for copies that a compute program writes, whose records name no weights, for a surface shader without the feature `morph` and while the pipeline of the variant compiles.
    [[nodiscard]] std::uint64_t followMotion(const View& view, const Draw& draw, const Mesh3D& mesh, const Material3D& material, std::uint64_t bits);
    void endMotion() noexcept;
    void drawSurface(const View& view, const Draw& draw, const MeshState& meshState, Applied& applied);
    void drawSurface(const View& view, const Draw& draw, const Material3D& material, const MeshState& meshState, Applied& applied);
    void drawCaps(const View& view, Applied& applied);
    [[nodiscard]] static MeshState getMeshState(const View& view, const Draw& draw, const Material3D& material, bool adds) noexcept;
    [[nodiscard]] std::uint64_t getColorBits(const View& view, const Draw& draw, const Mesh3D& mesh, const Material3D& material, bool adds = false) const;
    void collectOutlines(View& view);
    [[nodiscard]] static math::Rect2D getPixelBounds(const math::Mat4& viewProjection, const math::Sphere3D& sphere, int width, int height) noexcept;
    [[nodiscard]] float getViewPixelsPerPoint(const View& view) const noexcept;
    void prepareDebug(View& view);

    // The drawers of the drawings `lights3d`, `bounds3d` and `shadows3d`. The shadows of a view are planned after its drawing filled, so the drawer only marks the view, and `gatherDebugLines` shows the volumes of its tiles of spot and point lights and tints its surfaces by the cascade of the sun that shades them.
    static void drawLights(DebugDraw3D& draw);
    static void drawBounds(DebugDraw3D& draw);
    void markShadows(const DebugDraw3D& draw);
    void gatherDebugLines(View& view);
    void drawOutlineEdge(const View& view, const graphics::FramePass& pass, const math::Rect2D& clip);
    void drawDebugLines(const View& view, const graphics::FramePass& pass, const math::Rect2D& clip);
    void removeDebugDrawers();
    void postDebugLabels(const View& view);
    void prepareOutlines(View& view);
    [[nodiscard]] DebugView3D findDebugView(const Sight& sight) const noexcept;
    void checkDebugView(DebugView3D value) const;
    static void takeDebugCamera(Camera3D& target, const Camera3D& given);
    void prepareDebugView(View& view);
    void drawDebugView(View& view);
    void drawEyeLight(View& view);
    void drawDebugValues(const View& view, gpu::Device::Image values);
    void drawDebugMask(View& view);
    [[nodiscard]] const Material3D* findSubstitute(const View& view, const Draw& draw, const Mesh3D& mesh, const Material3D& material);
    [[nodiscard]] bool hasVariant(const graphics::Shader& shader, std::uint64_t bits, Pass pass);
    void noteDebugShader(const View& view, const graphics::Shader& shader, std::string_view feature);
    void drawOutlines(View& view);
    [[nodiscard]] MaskView makeMaskView(const View& view, bool jittered) const;
    [[nodiscard]] static Draw takeCopy(const Draw& draw, const RenderWorld3D::Instances& instances, std::uint32_t member, std::uint32_t place);
    [[nodiscard]] bool masksStencil(const View& view) const noexcept;
    [[nodiscard]] gpu::Device::PixelFormat getMaskDepthFormat(const View& view) const noexcept;
    [[nodiscard]] RenderState getMaskState(const View& view, const Draw& draw) const noexcept;
    [[nodiscard]] gpu::Device::Pipeline getMaskPipeline(const View& view, const Draw& draw, const MaskInk& ink, int samples);
    [[nodiscard]] static std::uint64_t getMaskBits(const View& view, const Draw& draw, const Mesh3D& mesh, const Material3D& material, const MaskInk& ink) noexcept;
    void drawMaskSurface(const View& view, const MaskView& mask, const Draw& draw, const MaskInk& ink, int samples, Applied& applied);
    void collectPostMasks(View& view);
    void preparePostMasks(View& view);
    void drawPostMasks(View& view);
    void drawMaskClouds(const View& view, const PostMaskPass& pass);
    [[nodiscard]] gpu::Device::Image mixPostMask(const View& view, std::size_t index, const std::array<graphics::GpuObject<gpu::Device::Image>, 3>& images, gpu::Device::Image before, gpu::Device::Image after);
    [[nodiscard]] gpu::Device::Pipeline getOutlinePipeline(const graphics::Shader& shader, std::uint64_t bits, const Mesh3D& mesh, int samples, MaskLayers layers, const RenderState& render);
    [[nodiscard]] static bool isWeighted(const View& view, const RenderWorld3D::Instances& instances, const Draw& draw, const Material3D& material) noexcept;
    [[nodiscard]] static bool sharesTag(std::span<const std::string> tags, std::span<const std::string> wanted) noexcept;
    void prepareTransparency(View& view);
    [[nodiscard]] gpu::Device::ColorAttachment getViewColor(const View& view, bool first, bool last, bool resolves) const;
    [[nodiscard]] static DrawPass getDrawPass(const View& view, const Material3D& material, Queue queue) noexcept;
    void layOverlays(const View& view, std::size_t overlays, bool clearsAdded);
    [[nodiscard]] static std::size_t findOverlays(const View& view);
    [[nodiscard]] static std::size_t findLastPass(const View& view, std::size_t first, std::size_t end, DrawPass pass);
    void beginBlendedPass(const View& view, DrawPass pass, bool clearsAdded, bool last, std::string_view label);
    void resolveAdded(const View& view, DrawPass lastPass);
    [[nodiscard]] gpu::Device::DepthStencilAttachment getViewDepth(const View& view, bool first, bool last) const;
    void drawWeighted(const View& view);
    void drawReactive(const View& view);
    void drawRevealage(const View& view, const Draw& draw, Applied& applied, Revealed revealed);
    [[nodiscard]] gpu::Device::Pipeline getRevealPipeline(const graphics::Shader& shader, std::uint64_t bits, const Mesh3D& mesh, const View& view, Revealed revealed);
    void layWeighted(const View& view);
    void copyLight(const View& view);
    void applyTransmissionBlock(const View& view);
    void prepareShadowSampler();
    void prepareScaleShader();
    void prepareScreenTexels();
    void loadSkyShader();
    [[nodiscard]] static bool showsBackground(const View& view) noexcept;
    [[nodiscard]] static bool fogsBackground(const View& view) noexcept;
    void drawSky(View& view);
    void drawBackgroundFog(const View& view);
    void drawBackground(View& view);
    void drawBackgroundDepth(const View& view);
    [[nodiscard]] math::Mat3 getBackgroundPlace(const View& view, bool fitsImage) const;
    [[nodiscard]] SkyBlock getSkyBlock(const View& view, const math::Mat3& place) const;
    [[nodiscard]] BackgroundDepthBlock getBackgroundDepthBlock(const View& view) const;
    void drawEnvironmentBackground(View& view);

    // Draws the background of a view with the shader of its sky and returns whether it drew, which it does once its pipeline compiled.
    [[nodiscard]] bool drawSkyShader(View& view);

    // Whether the pipeline of the motion that a shader gives the sky of a view still compiles, which the first call starts, in a view that follows motion.
    [[nodiscard]] bool awaitsSkyMotion(const View& view, const graphics::Shader& shader);
    [[nodiscard]] static SkyShader3D::Moment getSkyMoment(const View& view);
    void drawPanoramaBackground(const View& view);
    [[nodiscard]] static SkyStereoBlock joinSkyBlocks(const SkyBlock& first, const SkyBlock& second) noexcept;
    [[nodiscard]] static std::array<float, 4> getPanoramaTurn(const Camera3D::Background& background) noexcept;
    [[nodiscard]] static std::array<float, 4> getSkyTurn(const math::Quat& rotation) noexcept;
    [[nodiscard]] static std::array<float, 4> getSkyPlace(const View& view) noexcept;
    [[nodiscard]] static math::Vec3 getGroundEye(const View& view, const lighting3d::Environment3D::Ground& ground) noexcept;
    void findEnvironment(View& view);

    // Takes the environment of a view with the sun and the moon of its world as they are now, whose light the air of an atmosphere dims for the view.
    void takeSky(View& view);
    void takeEnvironment(View& view);

    // Whether the background of a view is a sky that a shader draws in the view, which a blurred one and one on a ground take from their cube instead.
    [[nodiscard]] static bool showsSkyShader(const View& view) noexcept;

    // Whether the picture of a view stays as it is, so the view waits for its own sky.
    [[nodiscard]] static bool keepsPicture(const View& view) noexcept;

    // The time of the world that the sky of a view shows, which stands still through the tiles of a capture and while the paths of an image gather.
    [[nodiscard]] double findSkyTime(const View& view, double now);
    [[nodiscard]] bool holdsSkyTime(const View& view) const noexcept;
    static void dimLights(View& view);

    // Takes what the clouds of a view leave of the light of the sun and the moon.
    void shadeLights(View& view);

    // Whether the background of a view shows clouds, which a blurred one takes from its bake instead.
    [[nodiscard]] static bool showsClouds(const View& view) noexcept;

    // The shares of the light of the sun and of the moon that arrive through the air, and whether they leave the lights of a world as other ones than they are.
    [[nodiscard]] static std::array<math::Vec3, 2> findArriving(const lighting3d::Environment3D::Options& options, const SkySight3D& sight);
    [[nodiscard]] static bool isDimming(const lighting3d::Environment3D::Options& options, const SkySight3D& sight) noexcept;

    // Gives the lights of the sun and the moon the light that arrives. Returns whether one of them shines.
    static bool dimBodies(const SkySight3D& sight, const std::array<math::Vec3, 2>& arriving, std::span<lighting3d::Light3D> lights);

    // Takes the sky and the lights of the world of the lightmap that bakes, as they reach the place of its mesh.
    void takeBakeSky();
    void updateLightmapBake();
    [[nodiscard]] static const std::optional<lighting3d::Environment3D>& getEnvironment(const View& view) noexcept;

    // The environment that the app gives a view, which another one may stand in for.
    [[nodiscard]] static const std::optional<lighting3d::Environment3D>& getOwnEnvironment(const View& view) noexcept;

    // The rotation that the world gives the environment of a view, which a camera with an environment of its own does without.
    [[nodiscard]] static math::Quat getWorldTurn(const View& view) noexcept;

    // Where a view sees the sky of an atmosphere from. The cells of an image show models side by side, so all of them see it from the origin of their world, wherever the image has room for them.
    [[nodiscard]] static math::Vec3 getSkyEye(const View& view) noexcept;

    // The lights of the world of a view, with the sun and the moon as the air dims them for its eye.
    [[nodiscard]] static std::span<const lighting3d::Light3D> getLights(const View& view) noexcept;
    [[nodiscard]] SkyBodiesBlock makeBodiesBlock(const View& view, const SkyEnvironmentBlock& environment) const;
    [[nodiscard]] static std::array<float, 4> getBackgroundFit(const Camera3D::Background& background, float viewAspect) noexcept;
    void runEffects(View& view);
    void keepLight(const View& view);
    [[nodiscard]] static math::Vec3 turnIntoView(const math::Mat4& view, math::Vec3 vector, float w) noexcept;
    void assignContactShadows(View& view, std::size_t taken) const;
    void assignScreenShadows(View& view, std::size_t taken) const;
    void prepareScreenShadows(View& view);
    void drawScreenShadows(View& view);
    void drawShadowVolumes(const View& view, const lighting3d::Light3D& light);
    void drawPlanarCasters(View& view, const lighting3d::Light3D& light);
    [[nodiscard]] bool castsDepth(const RenderWorld3D::Instances& instances, std::size_t place) const;
    [[nodiscard]] ViewEffect3D::Reconstruction makeReconstruction(const View& view) const noexcept;
    [[nodiscard]] static int getViews(const View& view) noexcept;
    [[nodiscard]] std::span<const ViewEffect3D::Eye> makeEyes(const View& view, bool steady, std::array<ViewEffect3D::Eye, gpu::Device::kMultiviewViews>& eyes) const noexcept;
    [[nodiscard]] std::span<const ViewEffect3D::Eye> makePreviousEyes(const View& view, std::array<ViewEffect3D::Eye, gpu::Device::kMultiviewViews>& eyes) const noexcept;
    void drawView(View& view);
    void drawUntoned(View& view);
    [[nodiscard]] static bool isUntoned(const Material3D& material) noexcept;
    void pairEyes(std::size_t first, std::size_t second);
    [[nodiscard]] static float getFogKind(const Material3D::Options& options) noexcept;
    void mergeEyes();
    [[nodiscard]] bool canMergeEyes(const View& first, const View& second);
    [[nodiscard]] bool drawsStereo(const graphics::Shader& shader);
    void prepareStereoImages(View& view);
    static void writeStereoBlock(View& view, const View& second);
    void applyViewBlock(const View& view);
    [[nodiscard]] static std::uint64_t getViewBits(const View& view) noexcept;
    [[nodiscard]] VertexInputs getVertexInputs(const graphics::Shader& shader, std::string_view program, const Mesh3D& mesh, bool contourNormals = false) const;
    [[nodiscard]] gpu::Device::Pipeline getMeshPipeline(const graphics::Shader& shader, const MeshState& meshState, std::uint64_t bits, const Mesh3D& mesh, const View& view);
    [[nodiscard]] gpu::Device::Pipeline getSurfacePipeline(const graphics::Shader& shader, std::uint64_t bits, const Mesh3D& mesh, const View& view, bool prepass, bool adds, const RenderState& render);
    [[nodiscard]] std::uint64_t getStateKey(std::uint64_t key, const RenderState& render);
    [[nodiscard]] static std::uint64_t foldStencilFace(const gpu::Device::StencilFace& face) noexcept;
    [[nodiscard]] static RenderState getViewState(const View& view, const RenderState& render) noexcept;
    [[nodiscard]] static bool testsStencil(const View& view, const Material3D& material) noexcept;
    void applyStencilReference(const View& view, const Draw& draw, const Material3D& material, Applied& applied);
    void applyStencilReference(std::uint8_t reference, Applied& applied);
    [[nodiscard]] gpu::Device::DepthStencil getDepthState(const RenderState& render) const noexcept;
    [[nodiscard]] static gpu::Device::Blend getBlend(const RenderState& render) noexcept;
    [[nodiscard]] static gpu::Device::ColorMask getWriteMask(Material3D::ColorWrite write) noexcept;
    [[nodiscard]] gpu::Device::Pipeline getSkyPipeline(const View& view, SkyProgram program);
    [[nodiscard]] gpu::Device::Pipeline getBackgroundDepthPipeline(const View& view, bool showsImage);
    [[nodiscard]] math::Mat4 getSkyToWorld(const View& view) const;

    // The matrix of a view without the position of its camera.
    [[nodiscard]] static math::Mat4 getTurn(const math::Mat4& viewMatrix) noexcept;

    // The rotation of the background of a view in its world, whose turn shows, or nothing for a background that stands still in the view, such as a color or a flat image.
    [[nodiscard]] static std::optional<math::Quat> getSkyRotation(const View& view);
    [[nodiscard]] static math::Quat getStarRotation(const View& view);

    // The motion of the sky of a view since the frame before, which the G-buffer keeps for the pixels without a surface. The matrix takes a point of the view in clip space to where the frame before showed that point of the sky, and is empty for a sky that stayed where it was.
    void drawSkyMotion(View& view);

    // Draws the motion that the shader of a sky declares, with that of the view, and returns whether it drew.
    [[nodiscard]] bool drawSkyShaderMotion(const View& view, const SkyMotion& first, const SkyMotion& second);
    void applyGroundMotion(const View& view, const std::array<float, 4>& pixels, const lighting3d::Environment3D::Ground& ground, const SkyMotion& first, const SkyMotion& second);
    [[nodiscard]] SkyMotion findSkyMotion(View& view) const;
    [[nodiscard]] static const lighting3d::Environment3D::Ground* findSkyGround(const View& view);
    [[nodiscard]] gpu::Device::Pipeline getSkyMotionPipeline(const View& view, SkyMotionProgram program);
    void applyCloudsMotion(const View& view, const std::array<float, 4>& pixels, const SkyMotion& first, const SkyMotion& second);
    [[nodiscard]] static std::array<float, 4> getCloudsSide(const math::Mat4& toWorld, float side) noexcept;
    [[nodiscard]] SkyStereoDepthBlock makeSkyStereoBlock(const View& view) const;
    [[nodiscard]] gpu::Device::PixelFormat chooseFormat(const Camera3D& camera) const;
    void resolveView(const View& view, std::size_t index);
    [[nodiscard]] gpu::Device::Image getAdded(const View& view);
    void adaptExposure(View& view);
    [[nodiscard]] bool canAdapt(const Camera3D& camera) const;
    [[nodiscard]] static math::Color getClearLight(const View& view) noexcept;
    void drawExposurePass(const graphics::RenderTarget& target, std::string_view program, bool layers, const gpu::Device::Bindings& bindings, std::span<const std::byte> block);
    [[nodiscard]] gpu::Device::Pipeline getExposurePipeline(std::string_view program, bool layers);
    [[nodiscard]] gpu::Device::Pipeline getResolvePipeline(gpu::Device::PixelFormat format);
    [[nodiscard]] gpu::Device::Pipeline getCasterPipeline(const graphics::Shader& shader, std::uint64_t bits, const Mesh3D& mesh, gpu::Device::PixelFormat format, int samples, std::string_view label);
    void drawTargetDepth(const View& view);
    void recordTargetDepth(const View& view, const graphics::RenderTarget& target, bool first, float nearest, float farthest);
    [[nodiscard]] TransitionImageRows getTransitionRows(const graphics::RenderTarget& image);
    void compositeTransition(const TransitionDraw& draw, const graphics::FramePass& pass);
    void drawLenses(Renderer3D& renderer, const std::shared_ptr<RenderWorld3D>& world, const Camera3D& camera, const Placement& placed, const math::Rect2D& destination, const ViewOptions& options);
    void drawLens(Renderer3D& renderer, const std::shared_ptr<RenderWorld3D>& world, const Camera3D& camera, Camera3D::Eye eye, const Placement& placed, LensDraw draw, const ViewOptions& options);
    void compositeLens(const LensDraw& draw, const graphics::FramePass& pass);
    [[nodiscard]] static std::array<float, 4> makeTangents(const Camera3D::Edges& edges) noexcept;

    // The pipeline of a program that covers an area of a destination in place of what lies there, such as a scene transition.
    [[nodiscard]] gpu::Device::Pipeline getCoverPipeline(graphics::Shader& shader, std::string_view program, const graphics::FramePass& pass);
    [[nodiscard]] static bool keepsDepth(const graphics::RenderTarget& target) noexcept;
    [[nodiscard]] static OutputBlock makeOutputBlock(const View& view);
    [[nodiscard]] gpu::Device::Pipeline getOutputPipeline(const graphics::FramePass& pass, bool over, const graphics::Shader& tone, unsigned variant, gpu::Device::ColorMask channels);
    [[nodiscard]] gpu::Device::Pipeline getOutputPipeline(const gpu::Device::ColorTarget& color, int samples, bool swapchain, const graphics::Shader& tone, unsigned variant);
    [[nodiscard]] static unsigned getOutputVariant(const View& view) noexcept;
    [[nodiscard]] static std::span<const std::string_view> getOutputFeatures(unsigned variant, std::array<std::string_view, kOutputFeatures.size()>& features) noexcept;
    [[nodiscard]] static gpu::Device::ColorTarget makeDestinationTarget(const graphics::FramePass& pass, bool over, gpu::Device::ColorMask channels) noexcept;

    graphics::Device& device;
    core::JobSystem& jobs;
    graphics::FrameComposer& composer;
    const Shaders3D& shaders;
    const std::uint32_t lightBudget;

    // The quality of the views, how often it changed, and the change that waits.
    Quality3D quality;
    std::uint64_t qualityVersion = 0;
    std::optional<QualityChange> qualityChange;
    DepthConvention3D depth;

    // What the device lets the views do, which they draw by and the capabilities answer with.
    DeviceSupport3D deviceSupport;

    // Whether compute programs list the lights of the clusters of the views on the GPU, which the modern tier does on a device with compute, through the programs of `clusters3d`.
    bool computesClusters = false;
    std::optional<graphics::Shader> clustersShader;

    // The compute program that bends the skinned and morphed casters of the shadow maps once for every pose, on a device that `MeshDeformation3D::preskins` names while the app keeps the package `preskin3d`.
    std::optional<graphics::ComputeProgram> preskinProgram;

    // Whether the casters of the view that draws are bent, which they are not while the program compiles.
    bool preskinned = false;
    bool bendsCasters = false;
    static constexpr std::string_view kPreskinProgram = "preskin3d";

    // The compute programs that cull the copies of the draws of many copies, on a device that `cullsCopies` names, in the order of `CullingProgram`, and the surfaces that hide copies: the most that a view draws, the smallest share of the narrower side of the view that one covers and the most indices it draws, past which its draw costs more than it saves.
    std::vector<graphics::ComputeProgram> cullingPrograms;
    static constexpr std::array<std::string_view, 4> kCullingPrograms{"culling3d_frustum", "culling3d_occlusion", "culling3d_first_level", "culling3d_level"};
    static constexpr std::size_t kMaxOccluders = 64;
    static constexpr float kOccluderShare = 0.1F;

    // The pixels of a tile of the shadow atlas that a texture whose holes let light through covers at most.
    static constexpr float kCutoutPixels = 256.0F;

    // The cutoff of a masked surface that shows nowhere, past what the smoothed edges of any texture reach.
    static constexpr float kHidingCutoff = 4.0F;

    static constexpr std::uint32_t kMaxOccluderIndices = 300'000;

    // The instances of a world that one job tests at a time.
    static constexpr std::size_t kClassifiedInstances = 1024;

    // The indices from 0 up that the draws of single instances and of batches read on the modern tier.
    graphics::Buffer instanceIndices;
    std::size_t indexCapacity = 0;

    // The planner and the cache of the shadow atlas, whose tiles of spot and point lights draw once in a frame, before the first view, with the draws of the casters of depth and of the transparent casters of each entry of the cache that draws in the frame and the view whose stream holds their runs, the texels on a side that the shadow maps took last, the atlas of the moments of the variance filters, with the images of each side of a tile that their blur passes through, and the transmittance map over it.
    ShadowPlanner3D planner;
    ShadowCache3D shadowCache;
    int shadowMapSize = 0;
    std::vector<std::vector<Draw>> localCasters;
    std::vector<std::vector<Draw>> localTransparent;
    std::vector<std::size_t> localViews;
    std::vector<std::uint8_t> localComplete;
    graphics::Texture shadowAtlas;
    graphics::GpuObject<gpu::Device::Sampler> shadowSampler;
    std::array<MomentsScratch, 5> momentsScratch;
    std::optional<graphics::Shader> tilesShader;

    // The format of the stencil images of the volumes and planar shadows, none on a device that draws no depth with stencil, and their programs.
    std::optional<graphics::Shader> screenShadowsShader;
    bool localDrawn = false;
    bool preparedShadowsWait = false;

    // Whether casters of the tiles that every view reads, and of the cascades that `shadowsHeld` names, wait for their pipelines in this frame.
    bool localShadowsWait = false;
    bool cascadesWait = false;

    std::optional<graphics::Shader> meshShader;
    // The standard surface, the surface shaders of the engine that the app carries and the package of the blocks of the library that none of them reads, whose bindings of the shader library every surface shader that the renderer draws declares alike.
    std::vector<graphics::Shader> librarySurfaces;

    // The surface of the contours of materials, which `Material3D::prepareContour` takes.
    std::optional<graphics::Shader> contourShader;

    // The surface of the wireframes of materials, which `Material3D::prepareWireframe` takes.
    std::optional<graphics::Shader> wireShader;
    std::optional<graphics::Shader> resolveShader;
    std::optional<graphics::Shader> exposureShader;
    std::optional<graphics::Shader> historyShader;
    std::optional<graphics::ComputeProgram> shadingRateProgram;
    std::optional<PathTracer3D::Programs> pathPrograms;
    std::optional<FogGrid3D::Programs> fogPrograms;

    // The cells that the programs of a view without a grid of its fog bind and never read, on a device whose stages read storage buffers.
    graphics::Buffer noFogCells;
    std::optional<graphics::Shader> skyShader;
    std::optional<graphics::Shader> scaleShader;
    std::optional<graphics::Shader> presentShader;
    std::optional<graphics::Shader> maskShader;
    std::optional<graphics::Shader> transitionShader;
    std::vector<TransitionDraw> transitions;

    // The images of the eyes behind lenses, in the order that the frame draws them, which keep their size from frame to frame.
    std::optional<graphics::Shader> lensShader;
    std::vector<LensDraw> lenses;
    std::vector<graphics::RenderTarget> lensImages;
    std::vector<TargetDepth> targetDepthRecords;
    std::optional<graphics::Shader> weightedShader;
    std::optional<SplatDrawer3D> splatDrawer;
    graphics::GpuObject<gpu::Device::Image> shadowStandIn;
    float frameSeconds = 0.0F;

    // The seconds of the frames so far, which the pulses of outlines follow.
    double elapsedSeconds = 0.0;
    bool reducedMotion = false;
    QualityController3D qualityController;
    QualityAdaptation3D adaptation;
    QualityController3D::Uses qualityUses;
    std::optional<gpu::Device::GpuFrameTime> gpuTime;
    double frameInterval = 0.0;
    bool untimedNoted = false;
    Parameters3D parameters;
    std::vector<PackedParameters> packedParameters;
    std::vector<std::byte> parameterBytes;

    // The parameters of the scene without its wind, which the views of impostors draw with, so a tree bakes as it stands in still air.
    Parameters3D stillParameters;
    float pixelsPerPoint = 1.0F;
    float screenHeadroom = 1.0F;
    graphics::Texture::ColorSpace screenColorSpace = graphics::Texture::ColorSpace::Srgb;
    std::optional<graphics::Shader> outlineShader;

    // The drawers of the debug drawings of the views, the drawings of the debug plugin that they join, the drawing of the view that the drawings fill, and the lines of the views of the frame with their shader.
    std::vector<std::shared_ptr<DebugDrawerEntry>> debugDrawers;
    debug::DrawingsClient drawings;
    DebugDraw3D* filling = nullptr;
    DebugLines3D debugLines;

    // The color of the drawing `bounds3d`.
    static constexpr math::Color kBoundsColor{0.48F, 0.74F, 1.0F, 1.0F};

    // The colors of the drawing of the shadows: the volume of a tile of a spot or point light, and the tint of each cascade of the sun from the nearest one.
    static constexpr math::Color kShadowVolumeColor{0.98F, 0.75F, 0.18F, 1.0F};
    static constexpr std::array<math::Color, ShadowPlanner3D::kCascades> kCascadeColors{{{0.95F, 0.25F, 0.25F, 0.3F}, {0.25F, 0.85F, 0.35F, 0.3F}, {0.30F, 0.50F, 1.0F, 0.3F}, {0.98F, 0.85F, 0.25F, 0.3F}}};
    std::optional<graphics::Shader> debugShader;
    bool prepassNoted = false;

    // Whether a view of the last frame adapted its exposure or ran an effect that still settles, and the count of the frames, which starts at 1.
    bool settling = false;
    std::uint64_t frame = 0;

    // What the views of the frame draw with less than the app asked for.
    Degradations3D degradations;

    // The cells of the table of rectangle lights as floats, which the modern tier reads from a storage buffer of its own and the portable tier from the first rows of the data image of each view, and the sampler that blends texels, which the moments of the shadows read through.
    std::vector<float> ltcCells;
    graphics::Buffer ltcBuffer;
    graphics::GpuObject<gpu::Device::Image> blackTexel;
    graphics::GpuObject<gpu::Device::Image> blackLayers;
    graphics::GpuObject<gpu::Device::Image> whiteTexel;
    graphics::GpuObject<gpu::Device::Image> whiteLayers;
    gpu::Device::Sampler linearSampler{};
    std::vector<View> views;
    std::size_t viewCount = 0;

    // The quads that the faces of the caps of every view draw, each a submesh of one mesh: those of the frame, those that the mesh holds, and the data that writes them.
    std::vector<ClipCap3D::Quad> capQuads;
    std::vector<ClipCap3D::Quad> writtenCapQuads;
    MeshData3D capData;
    Mesh3D capMesh;
    std::uint32_t numberedViews = 0;

    // The active view of each world that the last frame showed, which leaves with the next frame.
    std::vector<std::pair<std::weak_ptr<const RenderWorld3D>, ActiveView>> activeViews;
    std::optional<TraceMeshes3D> traceMeshes;

    // The lights of a world as each view that traces it sees them, while its scene takes them, and the worlds of the frame whose grids of light probes follow them.
    std::vector<std::span<const lighting3d::Light3D>> tracedLights;
    std::vector<LiveProbes3D::World> probeWorlds;
    std::uint64_t scenesMade = 0;

    // Whether the app showed its first complete frame.
    bool appShown = false;
    std::vector<WorldBuffer> buffers;
    std::vector<std::uint32_t> changedRecords;

    // The meshes whose motion a view followed in this frame and in the frame before.
    std::vector<Mesh3D> followedMeshes;
    std::vector<Mesh3D> followedBefore;
    std::vector<std::uint8_t> recordMarks;
    std::vector<std::uint64_t> cellDigests;
    std::vector<std::uint8_t> cellMoves;

    // The images of cells that asked for a drawing while the shader packages of 3D still read.
    std::vector<std::shared_ptr<ViewCells3D>> waitingCells;
    std::vector<std::uint32_t> copyRecords;
    std::vector<std::uint32_t> copiesOfRecords;
    std::uint64_t recordRevision = 0;

    // The uniform blocks that the program of each pipeline of a surface shader declares, by the pipeline, since a compiler leaves out a block that a variant never reads.
    std::unordered_map<std::uint64_t, ProgramBlocks> programBlocks;

    // The keys handed to the pipelines of render states that differ from the default.
    std::unordered_map<StateKey, std::uint64_t, StateKeyHash> stateKeys;

    // The pairs of eyes of the frame, the first eye before the second, and the shaders of surfaces that the views of two eyes met, whether each draws them.
    std::vector<std::pair<std::size_t, std::size_t>> eyePairs;
    std::vector<StereoShader> stereoShaders;

    // The debug view of every camera that names none, the shader of the debug views, the materials and the edges that they draw surfaces with, the variants of the shaders of the app that they asked for, and the shaders whose surfaces the log told that a debug view cannot show.
    DebugView3D debugView = DebugView3D::None;
    std::optional<graphics::Shader> debugViewShader;
    std::optional<graphics::Shader> eyeLightShader;
    Substitutes3D substitutes;
    MeshEdges3D meshEdges{device};
    std::vector<KnownVariant> knownVariants;
    std::vector<std::pair<DebugView3D, std::string>> notedShaders;
    bool drawing = false;

    // Whether the shader packages of 3D finished reading, and whether a view or a capture of this frame waited for them.
    bool shadersRead = false;
    bool waitedForShaders = false;
    Stats stats;
    SessionViews3D sessions{device, composer};
    EffectEntry::Registry effects;
    ToneEntry::Registry toneMappings;
    AntialiasingEntry::Registry antialiasings;
    PostEffectEntry::Registry postEffects;
    PickSourceEntry::Registry pickSources;
    PassEntry::Registry passes;
    debug::Picking* picking = nullptr;

    // The captures in the order they were asked for, the number of the last tile that drew, the skies that wait for their frame, the preparations in the order they were asked for, the picks that wait for their frame or their read, with the depth that their passes draw through, an empty depth of a view for the shaders that declare one and the target of a texel that their entries join, and the owner of the reads, which ends with the renderer.
    std::vector<CaptureJob> captures;
    std::uint64_t captureNumber = 0;
    std::vector<SkyJob> skies;
    std::vector<PreparationJob> preparations;
    std::vector<PickJob> picks;
    graphics::GpuObject<gpu::Device::Image> pickDepth;
    graphics::GpuObject<gpu::Device::Image> pickScene;
    bool pickSceneCleared = false;
    graphics::RenderTarget pickTarget;
    core::LifetimeSource reading;

    // The render targets whose depth a view of the frame wrote, which the first view of the frame clears, and the view, plus 1, whose shadows the atlas holds, which the views of its group read without drawing them again.
    std::vector<graphics::RenderTarget> depthTargets;
    std::size_t shadowsHeld = 0;
    AnchorProbes3D anchors;
    SceneDepthPass3D sceneDepths;
    EnvironmentBaker3D environments;
    SkyShader3D skyShaders;
    DecalAtlas3D decalAtlas;

    // The layers that the shadows and the reflection probes share, and the captures of the probes.
    LightLayers3D lightLayers;
    ProbeTiles3D probeTiles;
    ReflectionProbes3D reflectionProbes;
    LightProbeGrids3D lightProbeGrids;
    ImpostorBakes3D impostors;
    graphics::RenderTarget impostorTarget;

    // The lightmaps that bake, with the lights and the sky that the paths of the frame meet, and whether that sky still draws.
    LightmapBakes3D lightmapBakes;
    std::vector<lighting3d::Light3D> bakeLights;
    std::optional<LightmapBakes3D::Sky> bakeSky;
    bool bakeSkyWaits = false;
};

Renderer3D::State::State(graphics::Device& graphics, core::JobSystem& workers, graphics::FrameComposer& frames, const Shaders3D& packages, const RenderSettings3D& settings) : device(graphics), jobs(workers), composer(frames), shaders(packages), lightBudget(settings.lights), quality(settings.quality), deviceSupport(graphics.getGpu().getCapabilities()), planner(graphics, DepthConvention3D::of(graphics.getGpu().getCapabilities()), graphics.getGpu().getCapabilities().maxImageSize, deviceSupport.drawsMoments(), deviceSupport.drawsTransmittance()), shadowCache(planner), anchors(graphics, deviceSupport, degradations), sceneDepths(graphics), environments(graphics, frames, packages, deviceSupport.getTier(), std::min(settings.decalTextureSize, CloudLayers3D::kMaxShadowSide)), skyShaders(graphics), decalAtlas(graphics, frames, packages, settings.decalTextureSize), lightLayers(graphics, frames, packages, planner.getLayerWidth(), planner.getLayerHeight()), probeTiles(lightLayers.getWidth(), lightLayers.getHeight(), kMaxProbePages), reflectionProbes(graphics, frames, packages, environments, lightLayers, probeTiles), lightProbeGrids(graphics, frames, packages, lightLayers, probeTiles), impostors(graphics, frames, packages), lightmapBakes(graphics, frames, workers, packages) {
    device.follow({.released = [this](gpu::Device&) { forgetImages(); }, .refill = [this] { environments.refill(); }}, reading.getLifetime());
    const gpu::Device::Capabilities& capabilities = device.getGpu().getCapabilities();
    depth = DepthConvention3D::of(capabilities);

    computesClusters = deviceSupport.getTier() == Tier3D::Modern && capabilities.compute;
    startAdaptation();
}

// Runs before a lost GPU device goes, whose images and buffers held the frames so far. The views and the worlds start as new ones do, without a history, and a capture measures its whole view again before it goes on with the tile it was at.
void Renderer3D::State::forgetImages() {
    views.clear();
    viewCount = 0;
    capMesh = {};
    buffers.clear();
    lightmapBakes.forget();
    traceMeshes.reset();
    meshEdges.clear();
    shadowCache.forgetDrawn();
    shadowsHeld = 0;
    pickSceneCleared = false;
    anchors.forgetMeasures();
    environments.forgetReads();
    decalAtlas.forgetCopies();
    lightLayers.forget();
    reflectionProbes.forget();
    lightProbeGrids.forget();
    impostors.forget();
    sessions.forget();
    if (!captures.empty()) {
        CaptureJob& job = captures.front();
        job.step = CaptureStep::Measure;
        job.number = ++captureNumber;
        job.frames = 0;
        job.restarts = 0;
        job.exposure = {};
    }

    for (PickJob& job : picks) {
        if (job.step == PickStep::Reading) {
            job.step = PickStep::Drawing;
            job.number = ++captureNumber;
        }
    }

    for (PreparationJob& job : preparations) {
        job.ready = 0;
    }

    // The programs that a change of the quality prepared went with the device, so its views prepare again.
    if (qualityChange) {
        std::erase_if(preparations, [](const PreparationJob& job) { return job.forQuality; });
        qualityChange->collected = false;
        qualityChange->programs.clear();
    }
}

Renderer3D::State::Queue Renderer3D::State::getQueue(const Material3D& material) noexcept {
    if (Material3D::isTransmissive(material.getOptions())) {
        return Queue::Blend;
    }

    switch (material.getOptions().alphaMode) {
    case Material3D::AlphaMode::Opaque:
        return Queue::Opaque;
    case Material3D::AlphaMode::Mask:
    case Material3D::AlphaMode::Hashed:
        return Queue::Mask;
    case Material3D::AlphaMode::Blend:
        break;
    }

    return Queue::Blend;
}

Renderer3D::State::Queue Renderer3D::State::getDrawQueue(const Material3D& material) noexcept {
    return material.getOptions().overlay ? Queue::Overlay : getQueue(material);
}

Renderer3D::State::Queue Renderer3D::State::getDrawQueue(const Draw& draw) noexcept {
    return static_cast<Queue>(draw.key >> 62U);
}

// The material of the instance or of the pass whose part a draw shows.
const Material3D& Renderer3D::State::getPartedMaterial(const View& view, const RenderWorld3D::Instances& instances, const Draw& draw) noexcept {
    if (isCap(draw)) {
        return getCapMaterial(view, instances, draw);
    }

    const std::uint32_t slot = instances.meshes[draw.place].getSubmeshes(draw.level)[draw.submesh].material;
    return draw.pass != 0 ? view.passes[draw.pass - 1].material : getMaterial(instances.materials[draw.place], slot);
}

const Material3D& Renderer3D::State::getDrawMaterial(const View& view, const RenderWorld3D::Instances& instances, const Draw& draw) noexcept {
    const Material3D& material = getPartedMaterial(view, instances, draw);
    if (draw.part == Part::Contour) {
        return material.getContour();
    }

    return draw.part == Part::Wireframe ? material.getWireframe() : material;
}

bool Renderer3D::State::isCap(const Draw& draw) noexcept {
    return draw.part >= Part::CapMarks;
}

const Material3D& Renderer3D::State::getCapMaterial(const View& view, const RenderWorld3D::Instances& instances, const Draw& draw) noexcept {
    if (draw.part == Part::CapFace) {
        return view.caps[draw.cap].shape.getMaterial();
    }

    if (draw.part == Part::CapWipe) {
        return getMarksMaterial();
    }

    const std::uint32_t slot = instances.meshes[draw.place].getSubmeshes(draw.level)[draw.submesh].material;
    const Material3D& body = getMaterial(instances.materials[draw.place], slot);
    const bool moves = body.isDisplaced() || (body.hasShader() && body.getShells() == 0);
    return moves && getQueue(body) <= Queue::Mask ? body : getMarksMaterial();
}

const Material3D& Renderer3D::State::getMarksMaterial() noexcept {
    static const Material3D* const material = new Material3D(Material3D::create({.model = Material3D::Model::Unlit, .doubleSided = true}));
    return *material;
}

// The front faces add 1 and the back faces take 1 away, whatever lies before them, so the pixels where the ray of the eye enters the body before the plane hold another value than 0. The numbers wrap, so bodies that lie in one another keep their count in any order. The face draws where the count is not 0 and sets it back to 0 even where another surface hides it.
Renderer3D::State::RenderState Renderer3D::State::getCapState(const Draw& draw) noexcept {
    using Compare = gpu::Device::CompareFunction;
    using Operation = gpu::Device::StencilOperation;
    if (draw.part == Part::CapFace) {
        return {.stencil = Material3D::Stencil{.front = {.compare = Compare::NotEqual, .depthFail = Operation::Zero, .pass = Operation::Zero}}};
    }

    if (draw.part == Part::CapWipe) {
        return {.depthTest = Material3D::DepthTest::Always, .stencil = Material3D::Stencil{.front = {.pass = Operation::Zero}}, .marks = true};
    }

    return {.depthTest = Material3D::DepthTest::Always, .stencil = Material3D::Stencil{.front = {.pass = Operation::IncrementWrap}, .back = gpu::Device::StencilFace{.pass = Operation::DecrementWrap}}, .marks = true};
}

Renderer3D::State::RenderState Renderer3D::State::getDrawState(const Draw& draw, const Material3D& material) noexcept {
    if (!isCap(draw)) {
        return RenderState::of(material.getOptions());
    }

    const RenderState cap = getCapState(draw);
    if (cap.marks) {
        return cap;
    }

    RenderState face = RenderState::of(material.getOptions());
    face.stencil = cap.stencil;
    return face;
}

const Mesh3D& Renderer3D::State::getDrawMesh(const RenderWorld3D::Instances& instances, const Draw& draw) const noexcept {
    const bool faces = draw.part == Part::CapFace || draw.part == Part::CapWipe;
    return faces ? capMesh : instances.meshes[draw.place];
}

// The masks of outlines and effects take each surface of an instance once, without the passes that draw it again, its contour and the wireframe over it, while a wireframe that draws alone stands for the surface that it leaves out.
bool Renderer3D::State::coversMask(const View& view, const RenderWorld3D::Instances& instances, const Draw& draw) noexcept {
    if (draw.pass != 0 || draw.part == Part::Contour) {
        return false;
    }

    return draw.part == Part::Surface || !getPartedMaterial(view, instances, draw).drawsSurface();
}

// Textures reach the standard surface only from a mesh with texture coordinates, or along the projection of a material that projects them, normals and the textures past the base color only a lit surface, and tangents only those textures and the layers that read texture coordinates. The textures past the base color read the base color texture too, a white one for a material without it. The maps and the flakes of the layers read the texture coordinates too. A lit surface that projects its textures on a mesh without texture coordinates reads every texture of its material, so its programs stay few. A surface that transmits in its view reads the shadows and the light of the screen of its view whatever they hold, and all its textures once it has one, so the programs of transmission stay few, and they cut its alpha without a mask. A surface shader of its own takes every attribute that its mesh has, lit or unlit, since its hooks may read any of them, and tangents with normals.
std::uint64_t Renderer3D::State::getPipelineBits(const Mesh3D& mesh, const Material3D& material, bool shadowed, bool transmits) noexcept {
    const Material3D::Options& options = material.getOptions();
    const bool coordinates = mesh.has(MeshData3D::Semantic::Uv0);
    const bool lit = Material3D::isLit(options.model);
    const bool shaded = material.hasShader();
    const bool projected = !shaded && !coordinates && options.projection != Material3D::Projection::Uv;
    const bool simple = Material3D::isSimple(options.model);
    const bool display = !shaded && Material3D::isDisplay(options);
    if (simple || display) {
        return getPlainBits(mesh, material, shadowed) | (simple ? kSimpleBit | kLitBit : kDisplayBit) | getMeshBits(mesh, options);
    }

    const bool stretched = options.anisotropy > 0.0F || options.model == Material3D::Model::Hair;
    const bool layered = !shaded && lit && coordinates && (options.mapTexture.isValid() || options.flakes > 0.0F || stretched);
    const bool displaced = material.isDisplaced();
    const bool maps = !shaded && lit && coordinates && (material.hasSurfaceTextures() || displaced || (transmits && (options.baseColorTexture.isValid() || layered)));
    std::uint64_t variant = (projected ? kProjectedBit : 0U) | (displaced ? kDisplacedBit | kNormalBit : 0U);
    if (coordinates && (shaded || options.baseColorTexture.isValid() || maps || layered || material.hasExtendedAlpha())) {
        variant |= kTextureBit;
    }

    if (shaded && mesh.has(MeshData3D::Semantic::Normal)) {
        variant |= kNormalBit | (mesh.has(MeshData3D::Semantic::Tangent) ? kTangentBit : 0U);
    }

    if (lit) {
        variant |= kLitBit;
        if (mesh.has(MeshData3D::Semantic::Normal)) {
            variant |= kNormalBit;
        }

        if (shadowed || transmits) {
            variant |= kShadowBit;
        }

        if (transmits) {
            variant |= kTransmissionBit | kOcclusionBit;
        }
    }

    if (maps) {
        variant |= kMapsBit;
    }

    if ((maps || layered) && (variant & kNormalBit) != 0 && mesh.has(MeshData3D::Semantic::Tangent)) {
        variant |= kTangentBit;
    }

    if (mesh.has(MeshData3D::Semantic::Color)) {
        variant |= kColorBit;
    }

    if (!transmits && isMasked(options)) {
        variant |= kMaskBit;
    }

    return variant | getMeshBits(mesh, options);
}

// The cheap models and the models without lights compile fewer variants than the lit one. They read their textures alone or together, never tangents, and the maps of their material on a mesh with normals and texture coordinates, as `checkCoordinates` asks. A surface without lights reads the normal texture alone past the base color.
std::uint64_t Renderer3D::State::getPlainBits(const Mesh3D& mesh, const Material3D& material, bool shadowed) noexcept {
    const Material3D::Options& options = material.getOptions();
    const bool lit = Material3D::isLit(options.model);
    const bool normals = mesh.has(MeshData3D::Semantic::Normal);
    std::uint64_t variant = (normals ? kNormalBit : 0U) | (lit && shadowed ? kShadowBit : 0U) | (mesh.has(MeshData3D::Semantic::Color) ? kColorBit : 0U);
    if (isMasked(options)) {
        variant |= kMaskBit;
    }

    if (material.isDisplaced()) {
        variant |= kDisplacedBit;
    }

    if (mesh.has(MeshData3D::Semantic::Uv0)) {
        const bool surface = lit ? material.hasSurfaceTextures() : options.normalTexture.isValid();
        const bool maps = surface || material.hasExtensions() || (!normals && options.baseColorTexture.isValid());
        variant |= maps ? kMapsBit | kTextureBit : (options.baseColorTexture.isValid() ? kTextureBit : 0U);
    }

    return variant;
}

// The layout of the vertices of the mesh, the sides that the material draws and the skin and morph targets of the mesh, which name a pipeline besides the features of its variant.
std::uint64_t Renderer3D::State::getMeshBits(const Mesh3D& mesh, const Material3D::Options& options) noexcept {
    std::uint32_t attributes = 0;
    for (std::size_t index = 0; index < Mesh3D::kAttributes.size(); ++index) {
        if (mesh.has(Mesh3D::kAttributes[index])) {
            attributes |= 1U << index;
        }
    }

    const std::uint32_t sided = options.doubleSided ? 1U : 0U;
    const std::uint32_t layout = mesh.getLayout() == Mesh3D::Layout::SeparatePositions ? 1U : 0U;
    const std::uint32_t wide = mesh.getIndexType() == gpu::Device::IndexType::Uint32 ? 1U : 0U;
    return (sided << 8U) | (layout << 9U) | (attributes << 10U) | (wide << 16U) | getDeformBits(mesh);
}

// The base color texture reaches a surface along its texture coordinates or along its projection, and the textures past it reach a lit surface with the maps of its material or a lit surface that projects them.
bool Renderer3D::State::readsBaseColor(std::uint64_t bits) noexcept {
    return (bits & (kTextureBit | kProjectedBit)) != 0;
}

bool Renderer3D::State::readsSurfaceTextures(std::uint64_t bits) noexcept {
    return (bits & kMapsBit) != 0 || ((bits & kProjectedBit) != 0 && (bits & kLitBit) != 0);
}

std::uint32_t Renderer3D::State::getDeformBits(const Mesh3D& mesh) noexcept {
    return (mesh.isSkinned() ? kSkinBit : 0U) | (mesh.hasMorphTargets() ? kMorphBit : 0U);
}

// A surface of the G-buffer takes the normals of its mesh, or the normal of each face, and only a masked standard surface reads the alpha of its texture and of its vertex colors, while a surface shader of its own takes every attribute of its mesh, since its hook may turn its normal by them.
std::uint64_t Renderer3D::State::getSurfaceBits(const Mesh3D& mesh, const Material3D& material, std::uint64_t pipelineBits) noexcept {
    std::uint64_t variant = mesh.has(MeshData3D::Semantic::Normal) ? kNormalBit : 0U;
    if (material.hasShader()) {
        if ((variant & kNormalBit) != 0 && mesh.has(MeshData3D::Semantic::Tangent)) {
            variant |= kTangentBit;
        }

        return variant | (pipelineBits & (kTextureBit | kColorBit | kMaskBit | kLayoutBits | kDeformBits));
    }

    if (material.isDisplaced()) {
        variant |= kDisplacedBit | kExtensionsBit | kTextureBit | kNormalBit;
    }

    if ((pipelineBits & kMaskBit) != 0) {
        variant |= kMaskBit | (pipelineBits & (kTextureBit | kProjectedBit | kColorBit)) | (material.hasExtendedAlpha() ? kExtensionsBit : 0U);
    }

    return variant | (pipelineBits & (kLayoutBits | kDeformBits));
}

// The revealage of a standard surface reads the alpha of its texture and of its vertex colors, and a surface shader of its own takes every attribute of its mesh.
std::uint64_t Renderer3D::State::getRevealBits(const Mesh3D& mesh, const Material3D& material, std::uint64_t pipelineBits) noexcept {
    const std::uint64_t variant = pipelineBits & (kTextureBit | kProjectedBit | kColorBit | kLayoutBits | kDeformBits);
    if (!material.hasShader()) {
        return variant | (material.hasExtendedAlpha() ? kExtensionsBit : 0U) | (material.isDisplaced() ? kDisplacedBit | kNormalBit : 0U);
    }

    if (!mesh.has(MeshData3D::Semantic::Normal)) {
        return variant;
    }

    return variant | kNormalBit | (mesh.has(MeshData3D::Semantic::Tangent) ? kTangentBit : 0U);
}

// The caster bits of the shadow planner as the bits of the variants of the surface program.
std::uint64_t Renderer3D::State::getCasterVariant(std::uint32_t casterBits) noexcept {
    std::uint64_t variant = 0;
    if ((casterBits & ShadowPlanner3D::kTextureBit) != 0) {
        variant |= kTextureBit;
    }

    if ((casterBits & ShadowPlanner3D::kColorBit) != 0) {
        variant |= kColorBit;
    }

    if ((casterBits & ShadowPlanner3D::kMaskBit) != 0) {
        variant |= kMaskBit;
    }

    if ((casterBits & ShadowPlanner3D::kExtensionsBit) != 0) {
        variant |= kExtensionsBit;
    }

    if ((casterBits & ShadowPlanner3D::kProjectedBit) != 0) {
        variant |= kProjectedBit;
    }

    // A caster whose positions a compute program bent reads them in the place of its skin and its morph targets.
    if ((casterBits & ShadowPlanner3D::kPreskinnedBit) != 0) {
        variant |= kPreskinnedBit;
    } else {
        variant |= (casterBits & ShadowPlanner3D::kSkinBit) != 0 ? kSkinBit : 0U;
        variant |= (casterBits & ShadowPlanner3D::kMorphBit) != 0 ? kMorphBit : 0U;
    }

    if ((casterBits & ShadowPlanner3D::kMomentsBit) != 0) {
        variant |= kDepthMomentsBit;
    }

    if ((casterBits & ShadowPlanner3D::kTransmittanceBit) != 0) {
        variant |= kTransmittanceBit;
    }

    if ((casterBits & ShadowPlanner3D::kCausticsBit) != 0) {
        variant |= kCausticsBit;
    }

    if ((casterBits & ShadowPlanner3D::kNormalBit) != 0) {
        variant |= kNormalBit;
    }

    if ((casterBits & ShadowPlanner3D::kTangentBit) != 0) {
        variant |= kTangentBit;
    }

    if ((casterBits & ShadowPlanner3D::kStereoBit) != 0) {
        variant |= kStereoBit;
    }

    if ((casterBits & ShadowPlanner3D::kDisplacedBit) != 0) {
        variant |= kDisplacedBit;
    }

    return variant;
}

std::optional<Renderer3D::State::IndexRange> Renderer3D::State::getIndexRange(const Mesh3D& mesh, const MeshData3D::Submesh& submesh) noexcept {
    std::uint32_t first = submesh.firstIndex;
    std::uint32_t end = submesh.firstIndex + submesh.indexCount;
    if (const std::optional<Mesh3D::DrawRange>& range = mesh.getDrawRange()) {
        first = std::max(first, range->firstIndex);
        end = std::min(end, range->firstIndex + range->indexCount);
    }

    if (end <= first) {
        return std::nullopt;
    }

    const graphics::Buffer& arguments = mesh.getDrawArguments();
    const bool counted = arguments.isValid() && arguments.getUsage().indirect && end - first == mesh.getIndexCount();
    return IndexRange{.first = mesh.getFirstIndex() + first, .count = end - first, .arguments = counted ? arguments.getGpuBuffer() : gpu::Device::Buffer{}};
}

const graphics::Shader& Renderer3D::State::getSurfaceShader(const Material3D& material) const noexcept {
    return material.hasShader() ? material.getOptions().shader : *meshShader;
}

bool Renderer3D::State::isMirrored(const Draw& draw) noexcept {
    return (draw.key & ShadowPlanner3D::kMirroredKey) != 0;
}

// A contour draws the back faces of its mesh, which are the front faces of the mesh turned around, as those of a mirrored copy are, so a mirrored copy turns them twice. Its normals come from their own buffer where the mesh keeps one.
std::uint64_t Renderer3D::State::getDrawBits(const Draw& draw, const Mesh3D& mesh) noexcept {
    const bool contour = draw.part == Part::Contour;
    const std::uint64_t turned = isMirrored(draw) != contour ? kMirroredBit : 0U;
    return turned | (contour && mesh.getContourNormals().isValid() ? kNormalBit | kContourNormalsBit : 0U);
}

// A surface that fades between two levels of detail or that clip planes cross leaves points out as a masked one does.
std::uint64_t Renderer3D::State::getCutBits(const Draw& draw) noexcept {
    return draw.fade != 0 || draw.clips != 0 ? kMaskBit : 0U;
}

// An instance that takes no culling may reach past its bounds, so its planes count as crossing it.
ClipPlanes3D::Side Renderer3D::State::getClipSide(const ClipPlanes3D& clip, const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept {
    return instances.culled[place] != 0 ? clip.classify(instances.bounds[place]) : ClipPlanes3D::Side::Crossed;
}

// The shadow of an instance stays whole unless its material or its clip group cuts its shadows too, and the planes of a camera cut no shadow.
ClipPlanes3D::Side Renderer3D::State::getCasterSide(const RenderWorld3D::Instances& instances, std::uint32_t place, const Material3D& material) {
    const ClipOwners3D owners = ClipOwners3D::ofShadow(instances, place, material);
    return owners.cuts() ? getClipSide(owners.gather(), instances, place) : ClipPlanes3D::Side::Kept;
}

// The lit surfaces of a view read the light of the screen that its effects write and the shadows of its volumes and planes.
bool Renderer3D::State::readsScreenLight(const View& view) noexcept {
    return view.outputs.reflections || view.outputs.indirect || view.outputs.occlusion != gpu::Device::ColorMask::None || view.screenShadowCount > 0;
}

gpu::Device::FrontFace Renderer3D::State::getFrontFace(std::uint64_t bits) noexcept {
    return (bits & kMirroredBit) != 0 ? gpu::Device::FrontFace::Clockwise : gpu::Device::FrontFace::CounterClockwise;
}

// The records of a batch hold its mirrored copies after the others, and a range that the stream lists starts among its places.
std::uint32_t Renderer3D::State::getFirstCopy(const Draw& draw, const RenderWorld3D::Instances& instances) noexcept {
    if (draw.range.count > 0) {
        return draw.range.first;
    }

    return isMirrored(draw) ? instances.getCopyCount(draw.place, false) : 0U;
}

// How many records a draw covers: those of its run, or the copies of its batch that it takes.
std::uint32_t Renderer3D::State::getDrawnCopies(const Draw& draw, const RenderWorld3D::Instances& instances) noexcept {
    if (!instances.batches[draw.place].batched) {
        return draw.copies;
    }

    return draw.range.count > 0 ? draw.range.count : instances.getCopyCount(draw.place, isMirrored(draw));
}

int Renderer3D::State::bindMesh(gpu::Device::Bindings& bindings, const Mesh3D& mesh, const Material3D& material, const WorldBuffer& buffer, const Stream& stream, const Draw& draw, const RenderWorld3D::Instances& instances, bool joins) const {
    const std::span<const graphics::Buffer> vertexBuffers = mesh.getVertexBuffers();
    for (std::size_t index = 0; index < vertexBuffers.size(); ++index) {
        bindings.vertexBuffers[index] = vertexBuffers[index].getGpuBuffer();
    }

    bindings.indexBuffer = mesh.getIndexBuffer().getGpuBuffer();
    if (const gpu::Device::Image image = mesh.getDeformationImage(); image.isValid()) {
        bindings.textures[Deformations3D::kWorldSlot] = buffer.deformations.getImage();
        bindings.textures[Deformations3D::kMeshSlot] = image;
    }

    // A world without attributes binds the white texture for the shaders that declare the image, whose instances count none, so they read none of its texels.
    const gpu::Device::Image attributes = buffer.attributes.getImage();
    bindings.textures[InstanceAttributes3D::kSlot] = attributes.isValid() ? attributes : device.getWhiteTexture().getResource()->getImage();
    bindings.samplers[Deformations3D::kSamplerSlot] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    std::size_t records = vertexBuffers.size();
    if (draw.part == Part::Contour && mesh.getContourNormals().isValid()) {
        bindings.vertexBuffers[records] = mesh.getContourNormals().getGpuBuffer();
        ++records;
    }

    if (material.readsBarycentrics()) {
        if (!mesh.getBarycentrics().isValid()) {
            throw std::invalid_argument(std::format("The shader \"{}\" reads the barycentric coordinates of its mesh, which the mesh lacks. Give them to the data of the mesh with \"meshTools.addBarycentrics\", or load its model with the option \"barycentrics\".", material.getOptions().shader.getName()));
        }

        bindings.vertexBuffers[records] = mesh.getBarycentrics().getGpuBuffer();
        ++records;
    }

    if (draw.part == Part::CapFace || draw.part == Part::CapWipe) {
        const bool modern = deviceSupport.getTier() == Tier3D::Modern;
        if (modern) {
            bindings.storageBuffers[kInstanceRecordsStorage] = stream.caps.buffer.getGpuBuffer();
        }

        bindings.vertexBuffers[records] = (modern ? instanceIndices : stream.caps.buffer).getGpuBuffer();
        bindings.vertexOffsets[records] = static_cast<int>(draw.cap * (modern ? kInstanceIndexSize : kInstanceRecordSize));
        return 1;
    }

    if (draw.shells > 0) {
        bindShells(bindings, records, buffer, stream, draw, instances);
        return static_cast<int>(getDrawnCopies(draw, instances) * draw.shells);
    }

    // A draw whose copies the GPU culls reads the places that its task keeps, whose count the arguments of the task hold.
    if (joins && draw.culling > 0) {
        const std::uint32_t task = draw.culling - 1;
        bindings.storageBuffers[kInstanceRecordsStorage] = stream.culling.getTasks()[task].records;
        bindings.vertexBuffers[records] = stream.culling.getKept().getGpuBuffer();
        bindings.vertexOffsets[records] = static_cast<int>(stream.culling.getTarget(task) * kInstanceIndexSize);
        return static_cast<int>(getCullingCopies(draw, instances));
    }

    // The joined draws of a pool find their instances from the first instance of their arguments, which count from the start of the stream.
    if (joins && draw.joined > 0) {
        bindings.storageBuffers[kInstanceRecordsStorage] = buffer.buffer.getGpuBuffer();
        bindings.vertexBuffers[records] = stream.buffer.getGpuBuffer();
        return 0;
    }

    if (deviceSupport.getTier() == Tier3D::Modern) {
        return bindInstanceIndices(bindings, records, buffer, stream, draw, instances);
    }

    if (draw.copies > 1) {
        bindings.vertexBuffers[records] = stream.buffer.getGpuBuffer();
        bindings.vertexOffsets[records] = static_cast<int>(draw.first * kInstanceRecordSize);
        return static_cast<int>(draw.copies);
    }

    if (!instances.batches[draw.place].batched) {
        bindings.vertexBuffers[records] = buffer.buffer.getGpuBuffer();
        bindings.vertexOffsets[records] = static_cast<int>(draw.place * kInstanceRecordSize);
        return 1;
    }

    bindings.vertexBuffers[records] = (draw.range.listed ? stream.buffer : buffer.batches[draw.place].buffer).getGpuBuffer();
    bindings.vertexOffsets[records] = static_cast<int>(getFirstCopy(draw, instances) * kInstanceRecordSize);
    return static_cast<int>(getDrawnCopies(draw, instances));
}

// The first of the joined draws of a pool draws all of them through their arguments. Returns the instances that the draw hands the GPU, which may cull some of them itself.
std::size_t Renderer3D::State::drawRange(const Stream& stream, const Draw& draw, const IndexRange& range, int copies, bool joins) {
    gpu::Device& gpu = device.getGpu();
    if (joins && draw.culling == 0 && draw.joined > 0) {
        gpu.drawIndirect({.arguments = stream.argumentsBuffer.getGpuBuffer(), .offset = draw.arguments * sizeof(DrawArguments), .count = static_cast<int>(draw.joined)});
        std::size_t instances = 0;
        std::size_t triangles = 0;
        for (const DrawArguments& member : std::span(stream.arguments).subspan(draw.arguments, draw.joined)) {
            instances += member.instanceCount;
            triangles += std::size_t{member.instanceCount} * (member.indexCount / 3);
        }

        countDraw(triangles);
        return instances;
    }

    if (joins && draw.culling > 0) {
        gpu.drawIndirect(stream.culling.getDraw(draw.culling - 1));
    } else {
        drawIndices(range, copies, joins);
    }

    const auto instances = static_cast<std::size_t>(copies);
    countDraw(instances * (range.count / 3));
    return instances;
}

// The GPU counts the indices of one copy of a mesh that a compute program writes, in a pass of one view as every indirect draw. A draw of several copies takes every index, whose triangles past the count cover nothing.
void Renderer3D::State::drawIndices(const IndexRange& range, int copies, bool oneView) const {
    gpu::Device& gpu = device.getGpu();
    if (oneView && copies == 1 && range.arguments.isValid()) {
        gpu.drawIndirect({.arguments = range.arguments});
    } else {
        gpu.draw(static_cast<int>(range.first), static_cast<int>(range.count), copies);
    }
}

bool Renderer3D::State::drawsInCell(const View& view, const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept {
    const std::uint32_t cell = view.cells->findCell(instances.slots[place]);
    return cell != ViewCells3D::kNone && view.cells->hasChanged(cell) && !instances.splats[place];
}

// Nothing of an instance reaches a cell next to its own, whatever pose it takes.
void Renderer3D::State::scissorCell(const View& view, const RenderWorld3D::Instances& instances, const Draw& draw) {
    const math::Rect2D& area = view.cells->getArea(view.cells->findCell(instances.slots[draw.place]));
    device.getGpu().applyScissor({area.x - view.area.x, area.y - view.area.y, area.width, area.height});
}

void Renderer3D::State::countDraw(std::size_t triangles) noexcept {
    ++stats.drawCalls;
    stats.triangles += triangles;
}

// On the modern tier a draw reads the records of its world, or of its batch, from their storage buffer, by the indices of the stream of its runs, or by the indices from 0 up at the place of a single instance or at the start of a batch.
int Renderer3D::State::bindInstanceIndices(gpu::Device::Bindings& bindings, std::size_t slot, const WorldBuffer& buffer, const Stream& stream, const Draw& draw, const RenderWorld3D::Instances& instances) const {
    if (draw.copies > 1) {
        bindings.storageBuffers[kInstanceRecordsStorage] = buffer.buffer.getGpuBuffer();
        bindings.vertexBuffers[slot] = stream.buffer.getGpuBuffer();
        bindings.vertexOffsets[slot] = static_cast<int>(draw.first * kInstanceIndexSize);
        return static_cast<int>(draw.copies);
    }

    bindings.vertexBuffers[slot] = instanceIndices.getGpuBuffer();
    if (!instances.batches[draw.place].batched) {
        bindings.storageBuffers[kInstanceRecordsStorage] = buffer.buffer.getGpuBuffer();
        bindings.vertexOffsets[slot] = static_cast<int>(draw.place * kInstanceIndexSize);
        return 1;
    }

    bindings.storageBuffers[kInstanceRecordsStorage] = buffer.batches[draw.place].buffer.getGpuBuffer();
    if (draw.range.listed) {
        bindings.vertexBuffers[slot] = stream.buffer.getGpuBuffer();
    }

    bindings.vertexOffsets[slot] = static_cast<int>(getFirstCopy(draw, instances) * kInstanceIndexSize);
    return static_cast<int>(getDrawnCopies(draw, instances));
}

// The face of a cap takes the record of its instance with the matrices of its quad, whose vertices no skin bends.
void Renderer3D::State::writeCaps(View& view, const WorldBuffer& buffer) {
    if (view.caps.empty()) {
        return;
    }

    CapStream& stream = view.stream.caps;
    stream.records.resize(view.caps.size());
    for (const Draw& draw : view.capDraws) {
        if (draw.part != Part::CapFace) {
            continue;
        }

        const ClipCap3D& shape = view.caps[draw.cap].shape;
        InstanceRecord3D& record = stream.records[draw.cap];
        record = buffer.records[draw.place];
        record.deform = 0.0F;
        const std::array<std::array<float, 4>*, 3> rows{&record.row0, &record.row1, &record.row2};
        const std::array<std::array<float, 4>*, 3> previous{&record.previous0, &record.previous1, &record.previous2};
        for (std::size_t row = 0; row < rows.size(); ++row) {
            const math::Vec4 now = shape.getTransform().getRow(row);
            const math::Vec4 before = shape.getPreviousTransform().getRow(row);
            *rows[row] = {now.x, now.y, now.z, now.w};
            *previous[row] = {before.x, before.y, before.z, before.w};
        }
    }

    reserveIndices(stream.records.size());
    if (!stream.buffer.isValid() || stream.capacity < stream.records.size()) {
        stream.capacity = std::max(stream.records.size(), stream.capacity * 2);
        stream.buffer = device.createBuffer(stream.capacity * kInstanceRecordSize, getRecordOptions("haylen-caps3d"));
        stream.writtenRecords.clear();
    }

    if (stream.records == stream.writtenRecords) {
        return;
    }

    const std::span<const std::byte> written = std::as_bytes(std::span(stream.records));
    device.writeBuffer(stream.buffer, 0, written);
    stats.uploadedBytes += written.size_bytes();
    stream.writtenRecords.assign(stream.records.begin(), stream.records.end());
}

// The shells of a draw read the entries of its stream on the modern tier, whose records lie in the storage buffer of its world or of its batch, and the records of the shells themselves on the portable one.
void Renderer3D::State::bindShells(gpu::Device::Bindings& bindings, std::size_t slot, const WorldBuffer& buffer, const Stream& stream, const Draw& draw, const RenderWorld3D::Instances& instances) const {
    bindings.vertexBuffers[slot] = stream.shells.buffer.getGpuBuffer();
    if (deviceSupport.getTier() != Tier3D::Modern) {
        bindings.vertexOffsets[slot] = static_cast<int>(draw.firstShell * sizeof(ShellRecord));
        return;
    }

    const bool batched = instances.batches[draw.place].batched;
    bindings.storageBuffers[kInstanceRecordsStorage] = (batched ? buffer.batches[draw.place].buffer : buffer.buffer).getGpuBuffer();
    bindings.vertexOffsets[slot] = static_cast<int>(draw.firstShell * kInstanceIndexSize);
}

// The features of a variant follow the order that its shader declares them in, which the packages name their variants by. The standard surface reads its texture coordinates through its maps once it has them. A surface shader of its own reads the attributes of the mesh that its variants take, so the variant takes the most of the normals, tangents, texture coordinates and colors of the mesh that a variant of the shader takes, as a program leaves out the attributes it does not read.
std::string Renderer3D::State::getVariant(const graphics::Shader& shader, std::uint64_t bits, Pass pass) const {
    std::vector<std::string_view> features;
    std::optional<std::string> variant = findNearestVariant(shader, bits, pass, features);
    checkTakenFeatures(shader, features);
    if (variant) {
        checkLibrary(shader, *variant);
        return std::move(*variant);
    }

    std::string names;
    for (const std::string_view feature : features) {
        names += names.empty() ? std::format("\"{}\"", feature) : std::format(", \"{}\"", feature);
    }

    // A variant that the features of 3D of the app leave out of its package names the feature to declare.
    if (const std::optional<std::string_view> missing = shaders.getFeatures().findMissing(features)) {
        throw std::invalid_argument(Features3D::describeMissing(*missing));
    }

    // Every app keeps the lit variants of a surface, so a surface whose lines name them and whose package lacks them reads the extensions of the material in each one, which the app left out.
    const std::vector<std::string_view> declared = shader.getFeatures();
    const std::vector<std::string_view> taken = shader.getTakenFeatures();
    const bool losesLight = std::ranges::find(features, "lit") != features.end() && std::ranges::find(declared, "lit") == declared.end() && std::ranges::find(taken, "lit") != taken.end();
    if (losesLight) {
        checkTakenFeatures(shader, {kExtensionsFeature});
    }

    if (const std::optional<std::string_view> package = shaders.findName(shader)) {
        throw std::invalid_argument(SurfaceNeeds3D::describe(*package, shader, features));
    }

    if (names.empty()) {
        names = "\"none\"";
    }

    const std::string program = getProgram(shader);

    // Only the shadows draw a surface whose shader has no caster at all, and most such surfaces, such as a sky, cast none.
    const bool casts = pass != Pass::Caster || std::ranges::find(declared, Material3D::kCasterFeature) != declared.end();
    const std::string_view advice = casts ? "Add them" : "If the surface should cast no shadow, such as a sky, set \"castsShadows\" to \"false\" on its instance. Otherwise add them";
    throw std::invalid_argument(std::format("The shader \"{}\" has no variant with the features {}, which a draw of its material needs. {} to its \"@variants {}\" lines, or leave those lines out to take the variants of \"haylen/3d/{}.glsl\".", shader.getName(), names, advice, program, program));
}

// The package of a surface shader of its own tells the features that its variants take, so a draw that asks for one that its material graph or the app leaves out names that feature, also where a variant without an attribute of the mesh, such as its colors, would draw another image.
void Renderer3D::State::checkTakenFeatures(const graphics::Shader& shader, const std::vector<std::string_view>& asked) const {
    if (meshShader && shader == *meshShader) {
        return;
    }

    std::vector<std::string_view> needed;
    for (const std::string_view feature : shader.getTakenFeatures()) {
        if (std::ranges::find(asked, feature) != asked.end()) {
            needed.push_back(feature);
        }
    }

    const Features3D& kept = shaders.getFeatures();
    if (const std::optional<std::vector<std::string_view>> names = shader.getGraphFeatures()) {
        const std::string graph = std::format("{}{}", shader.getName(), MaterialGraph3D::kExtension);
        const Features3D named = Features3D::of(*names, std::format("The \"features\" of the material graph \"{}\"", graph));
        if (const std::optional<std::string_view> missing = named.findMissing(needed, kept)) {
            throw std::invalid_argument(Features3D::describeMissingInGraph(*missing, graph, !kept.has(*missing)));
        }
    }

    if (const std::optional<std::string_view> missing = kept.findMissing(needed)) {
        throw std::invalid_argument(Features3D::describeMissing(*missing, shader.getName()));
    }

    // The code of a surface that reads an attribute which none of its own variants takes would draw as if the mesh had none.
    const std::vector<std::string_view> declared = shader.getFeatures();
    for (const auto& [feature, attribute] : kReadAttributes) {
        if (std::ranges::find(needed, feature) != needed.end() && std::ranges::find(declared, feature) == declared.end()) {
            throw std::invalid_argument(std::format("The shader \"{}\" reads the {} of its mesh, which none of its variants takes, so the surface would draw without them. Add \"[{}]\" to its \"@variants {}\" lines.", shader.getName(), attribute, feature, getProgram(shader)));
        }
    }
}

// The variant with the features of the bits, or, for a surface shader of its own, the variant that leaves out the fewest attributes of the mesh, with the features that the bits asked for.
std::optional<std::string> Renderer3D::State::findNearestVariant(const graphics::Shader& shader, std::uint64_t bits, Pass pass, std::vector<std::string_view>& asked) const {
    if (std::optional<std::string> variant = findVariant(shader, bits, pass, asked)) {
        return variant;
    }

    constexpr std::uint32_t kAttributeBits = kNormalBit | kTangentBit | kTextureBit | kColorBit;
    const bool standard = meshShader && shader == *meshShader;
    const std::uint32_t attributes = standard ? 0U : static_cast<std::uint32_t>(bits & kAttributeBits);
    std::vector<std::string_view> fewer;
    for (int count = 1; count <= std::popcount(attributes); ++count) {
        for (std::uint64_t dropped = 1; dropped <= attributes; ++dropped) {
            if ((dropped & ~std::uint64_t{attributes}) != 0 || std::popcount(dropped) != count) {
                continue;
            }

            if (std::optional<std::string> variant = findVariant(shader, bits & ~dropped, pass, fewer)) {
                return variant;
            }
        }
    }

    return std::nullopt;
}

// The renderer fills the bindings of the shader library itself, so a variant of a surface shader compiled with another version of the library never reaches the device. The surface shaders of the engine that the app carries and the package `library3d`, which holds the blocks that none of them reads, were compiled with the library of the engine and tell its bindings for the language of the device.
void Renderer3D::State::checkLibrary(const graphics::Shader& shader, std::string_view variant) const {
    if (!shader.sharesLibraryWith(device, variant, librarySurfaces)) {
        throw std::invalid_argument(std::format("The shader \"{}\" was compiled with another version of the shader library. Run the app with \"haylen app run\", which compiles its shaders again.", shader.getName()));
    }
}

// The variant of the shader with exactly the features of the bits in the pass, after the check that the app declared the features of 3D it needs, with the features it asked for, which the sentence of a missing variant names.
std::optional<std::string> Renderer3D::State::findVariant(const graphics::Shader& shader, std::uint64_t bits, Pass pass, std::vector<std::string_view>& asked) const {
    asked.clear();
    if (pass == Pass::Additive) {
        asked.emplace_back("additive");
    } else if (pass == Pass::Surfaces) {
        asked.emplace_back("gbuffer");
    } else if (pass == Pass::Reveal) {
        asked.emplace_back("reveal");
    } else if (pass == Pass::Caster) {
        asked.emplace_back(Material3D::kCasterFeature);
    } else if (pass == Pass::Outline) {
        asked.emplace_back("outline");
    }

    // The standard surface draws the extensions of every material that has them, while a surface shader of its own gives them only where its variants take them.
    const std::vector<std::string_view> declared = shader.getFeatures();
    const bool standard = meshShader && shader == *meshShader;
    const bool layered = standard || std::ranges::find(declared, kExtensionsFeature) != declared.end();

    // Every variant of a source that cuts its points by its coverage hook cuts those of a mask too, so such a source may declare no mask.
    const bool cuts = std::ranges::find(declared, kCoverageFeature) != declared.end() && std::ranges::find(declared, kMaskFeature) == declared.end();
    for (const auto& [bit, feature] : kFeatureBits) {
        const bool readThroughMaps = bit == kTextureBit && (bits & kMapsBit) != 0;
        const bool unlayered = bit == kExtensionsBit && !layered;
        const bool covered = bit == kMaskBit && cuts;
        if ((bits & bit) != 0 && !readThroughMaps && !unlayered && !covered) {
            asked.push_back(feature);
        }
    }

    // A source whose variants write the depth of the points that its hook moves writes it in every pass, a source whose variants cut its points by its coverage hook cuts them in every pass, a source whose variants draw in shells draws them in every pass, a source whose variants read the barycentric coordinates of the mesh reads them in every pass, and a source whose variants reflect the lights by its light hook does so wherever it is lit.
    if (std::ranges::find(declared, kFragmentDepth) != declared.end()) {
        asked.push_back(kFragmentDepth);
    }
    if (std::ranges::find(declared, kCoverageFeature) != declared.end()) {
        asked.push_back(kCoverageFeature);
    }
    if (std::ranges::find(declared, Material3D::kShellsFeature) != declared.end()) {
        asked.push_back(Material3D::kShellsFeature);
    }
    if (std::ranges::find(declared, Material3D::kBarycentricFeature) != declared.end()) {
        asked.push_back(Material3D::kBarycentricFeature);
    }
    if (std::ranges::find(declared, kLightingFeature) != declared.end() && std::ranges::find(asked, "lit") != asked.end()) {
        asked.push_back(kLightingFeature);
    }

    std::vector<std::string_view> features;
    for (const std::string_view feature : declared) {
        if (std::ranges::find(asked, feature) != asked.end()) {
            features.push_back(feature);
        }
    }

    if (features.size() != asked.size()) {
        return std::nullopt;
    }

    std::optional<std::string> variant = shader.findVariant(getProgram(shader), features);
    if (!variant) {
        return std::nullopt;
    }

    if (const std::optional<std::string_view> missing = shaders.getFeatures().findMissing(features)) {
        throw std::invalid_argument(Features3D::describeMissing(*missing));
    }

    return variant;
}

// The program of a shader of a material, the surface program or the program of a raw shader.
std::string Renderer3D::State::getProgram(const graphics::Shader& shader) {
    std::vector<std::string> programs = shader.getSourcePrograms();
    return std::move(programs.front());
}

// The draw block and the blocks of the material go to the slots that the program of the pipeline declares, the blocks of a surface shader of its own in the order of the blocks of the shader, which the bytes of the material follow. The draw block takes the rows of the matrix of the pass that give the w of a point and its depth in the framebuffer, which a device whose clip space runs from -1 to 1 takes to the range from 0 to 1 of the framebuffer, and the eye of the pass, the point that the matrix takes to a w of 0 in the middle of the clip space, which for a pass of parallel rays lies at infinity along the direction in which its depth grows away from it, with the position of each eye of a pass of two views, and the eyes that the cameras of the views of the pass see for. The cutoff of a material that is not masked is 0, so the programs that cut every material by its alpha cut it nowhere.
void Renderer3D::State::applyMaterial(gpu::Device::Pipeline pipeline, const Material3D& material, AlphaDraw alpha, float noise, const View& view, const std::array<float, 16>& viewProjection, const ClipPlanes3D& clip, const std::array<float, 4>& outline, const Receiver& receiver, const std::optional<std::array<float, 4>>& ray, std::int8_t fade) {
    gpu::Device& gpu = device.getGpu();
    const Material3D::Options& options = material.getOptions();
    const auto declared = programBlocks.find(pipeline.id);
    const ProgramBlocks blocks = declared != programBlocks.end() ? declared->second : ProgramBlocks{};
    const auto declares = [blocks](int slot) { return (blocks.slots & (1U << static_cast<unsigned>(slot))) != 0; };
    if (declares(kDrawBlock)) {
        const std::array<float, 4> clipW{viewProjection[3], viewProjection[7], viewProjection[11], viewProjection[15]};
        std::array<float, 4> clipDepth{viewProjection[2], viewProjection[6], viewProjection[10], viewProjection[14]};
        if (depth.depthRange == math::Mat4::DepthRange::NegativeOneToOne) {
            for (std::size_t column = 0; column < clipDepth.size(); ++column) {
                clipDepth[column] = (clipDepth[column] + clipW[column]) * 0.5F;
            }
        }

        const Camera3D::Eye secondEye = view.eyeLayer == 0 ? views[*view.partner].camera.stereoEye : view.camera.stereoEye;

        // Only a masked surface has a cutoff, and one below every alpha keeps the whole of the others in the programs that cut. A cutoff above 1 lies so far past every alpha that the smoothed edges of a texture reach it nowhere.
        const float reached = options.alphaCutoff > 1.0F ? kHidingCutoff : options.alphaCutoff;
        const float cutoff = options.alphaMode == Material3D::AlphaMode::Mask ? reached : -1.0F;
        DrawBlock block{.settings = {cutoff, options.softDistance, static_cast<float>(alpha), noise}, .eye = view.block.eye, .time = view.block.time, .depth = view.depthNumbers, .outline = outline, .clipDepth = clipDepth, .clipW = clipW, .ray = ray ? *ray : getRay(viewProjection)};
        block.eyeSides = {static_cast<float>(view.camera.stereoEye), static_cast<float>(secondEye), static_cast<float>(view.width) / static_cast<float>(view.lightWidth), getFogKind(options)};
        const bool blends = options.alphaMode == Material3D::AlphaMode::Blend;
        const bool premultiplied = blends && options.blend == Material3D::Blend::Premultiplied;
        const bool adds = blends && options.blend == Material3D::Blend::Additive;
        block.material = {premultiplied ? 1.0F : 0.0F, options.flatShading ? 1.0F : 0.0F, options.dither ? 1.0F : 0.0F, adds ? 1.0F : 0.0F};
        block.receiver = {static_cast<float>(receiver.layers & 0xFFFFU), static_cast<float>(receiver.layers >> 16U), static_cast<float>(fade) / static_cast<float>(LodLevels3D::kSteps), receiver.shadows ? 1.0F : 0.0F};
        block.origin = {view.patternStart.x, view.patternStart.y, view.patternStart.z, 0.0F};
        if (view.eyeLayer == 0) {
            block.eyes = view.stereoBlock.eye;
        }

        const std::span<const math::Plane3D> planes = clip.getPlanes();
        for (std::size_t index = 0; index < planes.size(); ++index) {
            block.clipPlanes[index] = {planes[index].normal.x, planes[index].normal.y, planes[index].normal.z, planes[index].distance};
        }

        block.clipSets = {static_cast<float>(planes.size()), static_cast<float>(clip.getSetEnds()), 0.0F, 0.0F};
        gpu.applyUniforms(kDrawBlock, std::as_bytes(std::span(&block, 1)).first(blocks.drawSize));
    }

    if (!material.hasShader()) {
        if (declares(kMaterialBlock)) {
            const MaterialBlocks3D::Surface block = MaterialBlocks3D::makeSurface(options, static_cast<float>(alpha), noise);
            gpu.applyUniforms(kMaterialBlock, std::as_bytes(std::span(&block, 1)));
        }

        if (declares(kExtensionsBlock)) {
            const MaterialBlocks3D::Extensions block = MaterialBlocks3D::makeExtensions(options);
            gpu.applyUniforms(kExtensionsBlock, std::as_bytes(std::span(&block, 1)));
        }

        return;
    }

    const std::span<const std::byte> bytes = material.getUniformBytes();
    const std::vector<graphics::Shader::Block>& shared = options.shader.getBlocks();
    std::size_t offset = 0;
    for (std::size_t index = 0; index < shared.size(); ++index) {
        const graphics::Shader::Block& block = shared[index];
        if (declares(block.slot)) {
            const std::optional<Parameters3D::Place> place = Parameters3D::findPlace(block);
            gpu.applyUniforms(block.slot, place ? packParameters(options.shader, index, place->ofView ? &view : nullptr, view.impostor.has_value()) : bytes.subspan(offset, block.size));
        }

        offset += block.size;
    }
}

// The eye of a pass with 1, or the direction that a pass of parallel rays looks along with 0, which its matrix gives through its inverse.
std::array<float, 4> Renderer3D::State::getRay(const std::array<float, 16>& viewProjection) const {
    const math::Vec4 eye = math::Mat4{viewProjection}.getInverse() * math::Vec4{0.0F, 0.0F, 1.0F, 0.0F};
    const bool parallel = viewProjection[3] == 0.0F && viewProjection[7] == 0.0F && viewProjection[11] == 0.0F;
    if (parallel) {
        const math::Vec3 along = eye.getXyz().getNormalized() * (depth.reversedDepth ? -1.0F : 1.0F);
        return {along.x, along.y, along.z, 0.0F};
    }

    return {eye.x / eye.w, eye.y / eye.w, eye.z / eye.w, 1.0F};
}

// A block of parameters packs once in a frame for the scene, for the scene without its wind or for a view, whatever the draws that read it.
std::span<const std::byte> Renderer3D::State::packParameters(const graphics::Shader& shader, std::size_t block, const View* view, bool still) {
    const std::size_t size = shader.getBlocks()[block].size;
    // clang-format off
    const auto found = std::ranges::find_if(packedParameters, [&](const PackedParameters& packed) {
        return packed.shader == shader && packed.version == shader.getVersion() && packed.block == block && packed.view == view && packed.still == still;
    });
    // clang-format on
    if (found != packedParameters.end()) {
        return std::span<const std::byte>(parameterBytes).subspan(found->offset, size);
    }

    const std::size_t offset = parameterBytes.size();
    parameterBytes.resize(offset + size);
    const std::span<std::byte> bytes = std::span<std::byte>(parameterBytes).subspan(offset, size);
    (view != nullptr ? view->camera.parameters : still ? stillParameters : parameters).pack(shader, block, bytes);
    packedParameters.push_back({.shader = shader, .version = shader.getVersion(), .block = block, .view = view, .still = still, .offset = offset});
    return bytes;
}

void Renderer3D::State::forgetParameters() noexcept {
    packedParameters.clear();
    parameterBytes.clear();
}

// A texture past the slots with a sampler of their own, which only surfaces of the engine declare, reads through a sampler of the view.
void Renderer3D::State::bindMaterialTextures(gpu::Device::Bindings& bindings, const Material3D& material) const {
    const graphics::Shader& shader = material.getOptions().shader;
    for (const graphics::Shader::TextureSlot& slot : shader.getTextures()) {
        const graphics::Texture texture = material.getTextureAt(slot.slot);
        const graphics::Texture& bound = texture.isValid() ? texture : device.getWhiteTexture(slot.type);
        const auto place = static_cast<std::size_t>(slot.slot);
        if (place < bindings.samplers.size()) {
            bindTexture(bindings, place, bound);
        } else {
            bindings.textures[place] = bound.getResource()->getImage();
        }
    }
}

// The pipelines of a surface shader live with it, and the renderer keeps the blocks that the program of each one declares.
gpu::Device::Pipeline Renderer3D::State::keepPipeline(const graphics::Shader& shader, std::uint64_t key, const graphics::Shader::Program& program, graphics::GpuObject<gpu::Device::Pipeline> made) {
    ProgramBlocks blocks{.drawSize = program.blockSizes[kDrawBlock]};
    for (const int slot : program.blocks) {
        blocks.slots |= static_cast<std::uint8_t>(1U << static_cast<unsigned>(slot));
    }

    programBlocks[made.get().id] = blocks;
    return shader.keepPipeline(key, std::move(made));
}

bool Renderer3D::State::isMoments(lighting3d::Light3D::ShadowFilter filter) noexcept {
    return filter == lighting3d::Light3D::ShadowFilter::Vsm || filter == lighting3d::Light3D::ShadowFilter::Evsm;
}

// Every surface sorts first by the render order of its material within its queue, from the lowest. Opaque and masked surfaces then sort by pipeline, material and mesh, so the draws change state as seldom as they can, and then from front to back in coarse steps of distance, so near surfaces hide the work of far ones. Blended surfaces and those of the overlay queue sort from back to front by the distance of their instance alone, so every submesh of an instance draws together, in the order of its submeshes, and instances at the same distance draw in the order they joined the world. Transmissive surfaces draw first among the blended ones, over the copy of the light behind them, whatever their render order. The bits of a distance that is not negative leave the sign bit 0, so 31 bits hold it, and the low bits of the ids of a material and a mesh only group their draws, which `sharesDraw` tells apart by their ids.
std::uint64_t Renderer3D::State::makeKey(Queue queue, std::uint64_t pipeline, const Mesh3D& mesh, const Material3D& material, float distance) noexcept {
    const Material3D::Options& options = material.getOptions();
    const auto queueBits = static_cast<std::uint64_t>(queue) << 62U;
    const auto order = static_cast<std::uint64_t>(options.renderOrder - Material3D::kMinRenderOrder);
    const std::uint64_t distanceBits = getOrderedBits(distance);
    if (queue == Queue::Blend || queue == Queue::Overlay) {
        const std::uint64_t later = Material3D::isTransmissive(options) ? 0U : 1ULL << 61U;
        return queueBits | later | (order << 53U) | ((0x7FFFFFFFULL - distanceBits) << 22U);
    }

    return queueBits | (order << 54U) | (static_cast<std::uint64_t>(pipeline & 0x1FFFFU) << kPipelineShift) | (static_cast<std::uint64_t>(material.getId() & 0xFFFFU) << 21U) | (static_cast<std::uint64_t>(mesh.getId() & 0xFFFU) << 9U) | (distanceBits >> 23U);
}

// A blended surface with a soft distance fades into the depth of the G-buffer, and a transmissive one reads the light behind it instead.
bool Renderer3D::State::isSoft(const Material3D& material) noexcept {
    const Material3D::Options& options = material.getOptions();
    return options.softDistance > 0.0F && getQueue(material) == Queue::Blend && !Material3D::isTransmissive(options);
}

// A material reads the time of the world only through a shader of its own whose programs read it, so a view of the standard surface and of shaders that never read the time holds still while the time goes on.
bool Renderer3D::State::readsTime(const Material3D& material) {
    const graphics::Shader& shader = material.getOptions().shader;
    return shader.isValid() && std::ranges::any_of(kTimeUniforms, [&shader](std::string_view uniform) { return shader.readsUniform(uniform); });
}

// The alpha of a masked or a hashed material decides which points of its surface exist.
bool Renderer3D::State::isMasked(const Material3D::Options& options) noexcept {
    return options.alphaMode == Material3D::AlphaMode::Mask || options.alphaMode == Material3D::AlphaMode::Hashed;
}

// A surface writes its depth by its policy, where `Auto` writes the depth of every surface but a blended one.
bool Renderer3D::State::writesDepth(const Material3D::Options& options) noexcept {
    switch (options.depthWrite) {
    case Material3D::DepthWrite::Auto:
        return options.alphaMode != Material3D::AlphaMode::Blend;
    case Material3D::DepthWrite::Always:
    case Material3D::DepthWrite::Prepass:
        return true;
    case Material3D::DepthWrite::Never:
        break;
    }

    return false;
}

// A masked surface of a view with several samples in each pixel turns its alpha into the share of the samples it covers, so its cut edges smooth as the edges of its triangles do, as an opaque one that clip planes cross does, and with one sample it draws only where its alpha reaches the cutoff.
Renderer3D::State::AlphaDraw Renderer3D::State::getAlphaDraw(const Material3D::Options& options, int samples, bool clips) noexcept {
    if (options.alphaMode == Material3D::AlphaMode::Blend) {
        return AlphaDraw::Blend;
    }

    if (options.alphaMode == Material3D::AlphaMode::Hashed) {
        return AlphaDraw::Hashed;
    }

    return (options.alphaMode == Material3D::AlphaMode::Mask || clips) && samples > 1 ? AlphaDraw::Coverage : AlphaDraw::Solid;
}

// The bits of a float that is not negative grow with its value, so they order distances as integers do.
std::uint32_t Renderer3D::State::getOrderedBits(float distance) noexcept {
    return std::bit_cast<std::uint32_t>(std::isfinite(distance) ? std::max(distance, 0.0F) : 0.0F);
}

// The submesh slots past the list of materials take its last material.
const Material3D& Renderer3D::State::getMaterial(const std::vector<Material3D>& materials, std::uint32_t slot) noexcept {
    return materials[std::min<std::size_t>(slot, materials.size() - 1)];
}

// A surface folds its mesh and its material into the digest of the view by their numbers and versions, with every texture that the material reads, and tells whether one of them streams.
bool Renderer3D::State::foldSurface(std::uint64_t& digest, const Mesh3D& mesh, const Material3D& material) const {
    digest = fold(fold(fold(fold(digest, mesh.getId()), mesh.getVersion()), material.getId()), material.getVersion());
    const Material3D::Options& options = material.getOptions();
    if (options.shader.isValid()) {
        digest = parameters.digestScene(options.shader, fold(digest, options.shader.getVersion()));
        bool streams = false;
        for (const graphics::Shader::TextureSlot& slot : options.shader.getTextures()) {
            streams = foldTexture(digest, material.getTexture(slot.name)) || streams;
        }

        return streams;
    }

    bool streams = false;
    for (const graphics::Texture* texture : {&options.baseColorTexture, &options.metallicRoughnessTexture, &options.normalTexture, &options.occlusionTexture, &options.emissiveTexture, &options.matcapTexture, &options.mapTexture}) {
        streams = foldTexture(digest, *texture) || streams;
    }

    return streams;
}

// Asks for the levels of the streamed textures of a surface that its draw shows, by the pixels that one repeat of each texture covers at the point of the instance nearest to the camera. A texture that the surface reads another way, such as through a shader of the app, asks for every level.
void Renderer3D::State::askLevels(const View& view, const TexturedSurface& surface, const Material3D& material) const {
    const Material3D::Options& options = material.getOptions();
    if (options.shader.isValid()) {
        for (const graphics::Shader::TextureSlot& slot : options.shader.getTextures()) {
            device.requestLevels(material.getTexture(slot.name));
        }

        return;
    }

    device.requestLevels(options.matcapTexture);
    device.requestLevels(options.mapTexture);

    const float scale = options.projection == Material3D::Projection::World ? 1.0F : surface.scale;
    const float images = options.imageLayout == ImageLayout3D::Mono ? 1.0F : 2.0F;
    const float pixels = getPixelsPerMeter(view, surface.sphere) * scale * images;
    const std::array<const graphics::Texture*, 5> textures{&options.baseColorTexture, &options.metallicRoughnessTexture, &options.normalTexture, &options.occlusionTexture, &options.emissiveTexture};
    const std::array<const Material3D::TextureTransform*, 5> transforms = Material3D::getTransforms(options);
    for (std::size_t index = 0; index < textures.size(); ++index) {
        if (!textures[index]->isStreamed()) {
            continue;
        }

        const Material3D::TextureTransform& transform = *transforms[index];
        const float repeat = surface.mesh != nullptr ? surface.mesh->getRepeatSize(surface.slot, transform.texCoord) : 1.0F;
        const float meters = options.projection == Material3D::Projection::Uv ? repeat : 1.0F / options.projectionScale;
        const float repeats = std::min(std::abs(transform.scale.x), std::abs(transform.scale.y));
        device.requestLevels(*textures[index], pixels * meters / repeats);
    }
}

// The shadows of a surface with holes read its textures at the size of a tile of the shadow atlas alone.
void Renderer3D::State::askCutoutLevels(const Material3D& material) const {
    const Material3D::Options& options = material.getOptions();
    if (options.shader.isValid()) {
        for (const graphics::Shader::TextureSlot& slot : options.shader.getTextures()) {
            device.requestLevels(material.getTexture(slot.name), kCutoutPixels);
        }
    } else if (options.alphaMode != Material3D::AlphaMode::Opaque) {
        device.requestLevels(options.baseColorTexture, kCutoutPixels);
        device.requestLevels(options.mapTexture, kCutoutPixels);
    }
}

// The most pixels of the view that a meter of an instance covers, where its bounds come nearest to the camera.
float Renderer3D::State::getPixelsPerMeter(const View& view, const math::Sphere3D& bounds) noexcept {
    const Camera3D& sight = getSightCamera(view);
    const float pixels = std::max(view.projection.get(0, 0) * static_cast<float>(view.width), view.projection.get(1, 1) * static_cast<float>(view.height)) * 0.5F;
    const bool perspective = view.projection.get(3, 3) == 0.0F;
    return perspective ? pixels / std::max(math::Vec3::distance(bounds.center, sight.position) - bounds.radius, sight.nearPlane) : pixels;
}

// The largest scale that an instance gives its mesh. The joints of a skin may scale it too, so a skinned instance measures its posed bounds.
float Renderer3D::State::getLargestScale(const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept {
    const Mesh3D& mesh = instances.meshes[place];
    if (mesh.isSkinned() && mesh.getSphere().radius > 0.0F) {
        return instances.bounds[place].radius / mesh.getSphere().radius;
    }

    const math::Vec3& scale = instances.scales[place];
    const RenderWorld3D::Batch& batch = instances.batches[place];
    return std::max({std::abs(scale.x), std::abs(scale.y), std::abs(scale.z)}) * (batch.batched ? batch.scale : 1.0F);
}

// A texture folds its number, the revision of its pixels and, where the GPU draws into it, its last write, and tells whether it streams. The passes of a frame write after its views fold, so what they draw into a texture starts the next frame over.
bool Renderer3D::State::foldTexture(std::uint64_t& digest, const graphics::Texture& texture) const {
    if (!texture.isValid()) {
        return false;
    }

    const graphics::TextureResource& resource = *texture.getResource();
    digest = fold(fold(digest, resource.getId()), resource.getRevision());
    if (resource.isTarget()) {
        digest = fold(digest, device.getLastWrite(texture));
    }

    return resource.isStreamed();
}

// The background image, the environment and the effects belong to the camera of each view, so the views of a group fold their own.
void Renderer3D::State::foldCamera(View& view) const {
    foldTexture(view.digest, view.camera.background.image);
    device.requestLevels(view.camera.background.image);
    device.requestLevels(view.camera.background.depth);
    view.digest = fold(view.digest, view.environment ? view.environment->revision : 0U);
    if (view.camera.clear == Camera3D::Clear::Environment && view.environment) {
        view.digest = fold(view.digest, getEnvironment(view)->getVersion());
    }

    // Clouds in the wind move behind a camera that holds still, and so does their shadow.
    if (view.environment && CloudLayers3D::isMoving(getEnvironment(view)->getOptions())) {
        view.readsTime = true;
    }

    // A sky that a shader moves by the time moves behind a camera that holds still too, and so does its light where the environment asks for it.
    if (view.environment && getEnvironment(view)->getOptions().sky == lighting3d::Environment3D::Sky::Shader) {
        const lighting3d::Environment3D::Options& options = getEnvironment(view)->getOptions();
        const bool showsTime = showsSkyShader(view) && !holdsSkyTime(view);
        view.digest = fold(fold(view.digest, options.shader.getVersion()), view.sharpSky ? 1U : 0U);
        view.readsTime = view.readsTime || (SkyShader3D::readsTime(options.shader) && (showsTime || options.lightInterval > 0.0F));
    }

    if (const std::optional<math::Quat> rotation = getSkyRotation(view)) {
        for (const float value : {rotation->x, rotation->y, rotation->z, rotation->w}) {
            view.digest = fold(view.digest, std::bit_cast<std::uint32_t>(value));
        }
    }

    const Camera3D& sight = getSightCamera(view);
    view.digest = fold(view.digest, static_cast<std::uint64_t>(sight.clipMode));
    for (const math::Plane3D& plane : sight.clipPlanes) {
        for (const float value : {plane.normal.x, plane.normal.y, plane.normal.z, plane.distance}) {
            view.digest = fold(view.digest, std::bit_cast<std::uint32_t>(value));
        }
    }

    for (const std::shared_ptr<ViewEffect3D>& effect : view.effects) {
        view.digest = fold(view.digest, std::hash<const ViewEffect3D*>{}(effect.get()));
    }

    for (const RenderWorld3D::Part::Effect& effect : view.partEffects) {
        view.digest = fold(fold(view.digest, std::hash<const PostEffect3D*>{}(effect.value.get())), effect.revision);
    }
}

// Mixes a value into a digest with the finalizer of SplitMix64, so a change of any value changes the digest but for odds of 1 in 2 to the 64.
std::uint64_t Renderer3D::State::fold(std::uint64_t digest, std::uint64_t value) noexcept {
    std::uint64_t mixed = digest + value + 0x9E3779B97F4A7C15ULL;
    mixed = (mixed ^ (mixed >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    mixed = (mixed ^ (mixed >> 27U)) * 0x94D049BB133111EBULL;
    return mixed ^ (mixed >> 31U);
}

math::Rect2D Renderer3D::State::placePart(const math::Rect2D& part, const math::Rect2D& destination) noexcept {
    return {destination.x + part.x * destination.width, destination.y + part.y * destination.height, part.width * destination.width, part.height * destination.height};
}

// The identity of an instance or of a copy of its batch stays the same while it lives and takes one of the bytes from 1 to 254 of the G-buffer, far from those of the instances and copies next to it, while the shaders that write no identity leave 255.
float Renderer3D::State::getRecordIdentity(std::uint32_t slot, std::size_t copy) noexcept {
    constexpr std::uint64_t kIdentities = 254;
    const std::uint64_t turned = std::uint64_t{slot} * 97U + std::uint64_t{copy} * 61U;
    return static_cast<float>(turned % kIdentities + 1U) / 255.0F;
}

// The slot of the handle of the instance at the place and the generation of that slot, which change when another instance takes the place.
std::uint64_t Renderer3D::State::getIdentity(const RenderWorld3D::Instances& instances, std::size_t place) noexcept {
    const std::uint32_t slot = instances.slots[place];
    return (static_cast<std::uint64_t>(instances.generations[slot]) << 32U) | slot;
}

// The maps of the material read their texture array through a sampler that repeats, and a material without maps reads the white texture array.
void Renderer3D::State::bindMaps(gpu::Device::Bindings& bindings, const Material3D& material) const {
    const Material3D::Options& options = material.getOptions();
    const graphics::Texture& mapTexture = options.mapTexture.isValid() ? options.mapTexture : device.getWhiteTexture(gpu::Device::TextureType::Array);
    graphics::Texture::Options sampling = mapTexture.getOptions();
    sampling.setWrap(graphics::Texture::Wrap::Repeat);
    bindings.textures[kMapTextureSlot] = mapTexture.getResource()->getImage();
    bindings.samplers[kMapSamplerSlot] = device.getSampler(sampling);
    if (material.isDisplaced()) {
        bindings.textures[kDisplacementSlot] = mapTexture.getResource()->getImage();
        bindings.samplers[Deformations3D::kSamplerSlot] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    }
}

// What reads texture coordinates needs a mesh that has them: stochastic tiling along them, the maps and the flakes, and a texture or a map that reads the second ones, since a mesh without them gives the first ones in their place. The textures of a projection read none.
void Renderer3D::State::checkCoordinates(const Mesh3D& mesh, const Material3D& material) {
    if (material.hasShader()) {
        return;
    }

    const Material3D::Options& options = material.getOptions();
    const bool projects = options.projection != Material3D::Projection::Uv;
    if (!mesh.has(MeshData3D::Semantic::Uv0)) {
        if (options.stochasticTiling && !projects) {
            throw std::invalid_argument("A material that tiles its textures at random along their texture coordinates draws on a mesh with texture coordinates, which the mesh it draws lacks. Give the mesh texture coordinates, or project the textures of the material along the world or the mesh with its \"projection\".");
        }

        if (projects && (Material3D::isSimple(options.model) || Material3D::isDisplay(options))) {
            throw std::invalid_argument(std::format("A material of the model \"{}\" projects its textures on a mesh with texture coordinates, which the mesh it draws lacks. Give the mesh texture coordinates, or the material the model \"lit\" or \"unlit\".", core::EnumNames<Material3D::Model>::name(options.model)));
        }

        if (options.model == Material3D::Model::Hair) {
            throw std::invalid_argument("The strands of a material of the model \"hair\" run along the texture coordinates of the mesh it draws, which the mesh lacks. Give the mesh texture coordinates.");
        }

        if (options.mapTexture.isValid() || options.flakes > 0.0F) {
            throw std::invalid_argument("The maps and the flakes of a material read the texture coordinates of the mesh it draws, which the mesh lacks. Give the mesh texture coordinates, or leave the map texture and the flakes out of the material.");
        }

        return;
    }

    const bool plain = Material3D::isSimple(options.model) || Material3D::isDisplay(options);
    if (plain && material.hasExtensions() && !mesh.has(MeshData3D::Semantic::Normal)) {
        throw std::invalid_argument(std::format("A material of the model \"{}\" reads its maps, its projection, its stochastic tiling and its normals in the space of the mesh on a mesh with normals, which the mesh it draws lacks. Give the mesh normals, or the material the model \"lit\" or \"unlit\".", core::EnumNames<Material3D::Model>::name(options.model)));
    }

    if (material.isDisplaced() && !mesh.has(MeshData3D::Semantic::Normal)) {
        throw std::invalid_argument("The displacement map of a material moves the vertices of the mesh it draws along their normals, which the mesh lacks. Give the mesh normals, or leave the displacement map out of the material.");
    }

    if (mesh.has(MeshData3D::Semantic::Uv1) || !Material3D::readsSecondCoordinates(options)) {
        return;
    }

    throw std::invalid_argument("A texture or a map of a material reads the second texture coordinates, which the mesh it draws lacks. Give the mesh second texture coordinates, or set the \"texCoord\" of its transform to 0.");
}

// A material without the texture of a slot reads the white texture of the device there.
void Renderer3D::State::bindTexture(gpu::Device::Bindings& bindings, std::size_t slot, const graphics::Texture& texture) const {
    const graphics::Texture& bound = texture.isValid() ? texture : device.getWhiteTexture();
    bindings.textures[slot] = bound.getResource()->getImage();
    bindings.samplers[slot] = device.getSampler(bound.getOptions());
}

// A spot light gives the cosine of its outer angle and the scale that takes the cosines of its cone from 0 at the outer angle to 1 at the inner one, which grows without bound as the angles meet, so the cone ends at a hard edge. A hemisphere light gives its ground color times its intensity, and a directional light half of the angle between the middle and the edge of its source, by which the source widens a highlight.
std::array<float, 4> Renderer3D::State::getLightExtra(const RenderWorld3D& world, const lighting3d::Light3D& light) noexcept {
    if (light.profile) {
        const std::optional<std::size_t> profile = world.findLightProfile(*light.profile);
        return {static_cast<float>(profile.value_or(0) + 1), packProfileWidth(light.widthAxis), 0.0F, packSource(light.sourceRadius)};
    }

    if (light.type == lighting3d::Light3D::Type::Spot) {
        const float outer = std::cos(light.outerConeAngle);
        const float spread = std::cos(light.innerConeAngle) - outer;
        const float scale = spread > 0.0F ? 1.0F / spread : std::numeric_limits<float>::max();
        return {outer, scale, 0.0F, packSource(light.sourceRadius)};
    }

    if (light.type == lighting3d::Light3D::Type::Hemisphere) {
        lighting3d::Light3D below = light;
        below.color = light.groundColor;
        const math::Color ground = below.getLinearColor();
        return {ground.r * light.intensity, ground.g * light.intensity, ground.b * light.intensity, 0.0F};
    }

    if (light.type == lighting3d::Light3D::Type::Point) {
        return {0.0F, 0.0F, 0.0F, packSource(light.sourceRadius)};
    }

    if (light.type == lighting3d::Light3D::Type::Directional) {
        return {light.sourceAngle * 0.25F, 0.0F, 0.0F, 0.0F};
    }

    if (light.isArea()) {
        const math::Vec3 across = light.widthAxis * (light.size.x * 0.5F);
        return {across.x, across.y, across.z, light.size.y * 0.5F};
    }

    return {};
}

// The radius of the source of a point or spot light in whole millimeters, above the channel that shares its number.
float Renderer3D::State::packSource(float radius) noexcept {
    return std::round(std::min(radius, kMaxPackedSource) * 1000.0F) * static_cast<float>(kSourceStep);
}

int Renderer3D::State::getChannel(const LightRecord& record) noexcept {
    return static_cast<int>(record.extra[3]) % kSourceStep;
}

// The width axis of a light with a profile in one float, which holds two whole numbers of 12 bits of the octahedral encoding of the axis exactly.
float Renderer3D::State::packProfileWidth(const math::Vec3& axis) noexcept {
    const float sum = std::abs(axis.x) + std::abs(axis.y) + std::abs(axis.z);
    float x = axis.x / sum;
    float y = axis.y / sum;
    if (axis.z < 0.0F) {
        const float foldedX = (1.0F - std::abs(y)) * (x >= 0.0F ? 1.0F : -1.0F);
        const float foldedY = (1.0F - std::abs(x)) * (y >= 0.0F ? 1.0F : -1.0F);
        x = foldedX;
        y = foldedY;
    }

    const float high = std::round((x * 0.5F + 0.5F) * 4095.0F);
    const float low = std::round((y * 0.5F + 0.5F) * 4095.0F);
    return high * 4096.0F + low;
}

// The views and the captures of 3D wait without drawing until the shader packages finished reading on the I/O pool, which their first request starts, so no frame waits for a read.
bool Renderer3D::State::waitsForShaders() {
    if (!shadersRead) {
        shaders.preload();
        shadersRead = shaders.isLoaded();
        waitedForShaders = waitedForShaders || !shadersRead;
    }

    return !shadersRead;
}

// The pipelines of the surfaces compile asynchronously on a device that compiles them in the background, so the draws of a view start them side by side, and a draw whose pipeline still compiles is skipped and counted.
bool Renderer3D::State::waitsForPipeline(gpu::Device::Pipeline pipeline) {
    if (device.getGpu().getPipelineState(pipeline) != gpu::Device::PipelineState::Compiling) {
        return false;
    }

    ++stats.waitingDraws;
    return true;
}

// A caster that a compute program bends waits for that program as it waits for its pipeline, since the positions it draws come from both.
bool Renderer3D::State::waitsForCaster(gpu::Device::Pipeline pipeline, std::uint32_t casterBits) {
    if ((casterBits & ShadowPlanner3D::kPreskinnedBit) == 0 || preskinned) {
        return waitsForPipeline(pipeline);
    }

    bendsCasters = true;
    ++stats.waitingDraws;
    return true;
}

// The programs are made the first time a view needs them, and their stages start compiling on the queue of preparations where the device compiles a program when it is made.
void Renderer3D::State::loadShaders() {
    if (meshShader) {
        return;
    }

    meshShader = shaders.get("mesh3d");
    librarySurfaces.push_back(*meshShader);
    librarySurfaces.push_back(graphics::Shader::parse(core::EmbeddedFiles::getLibrary3DShader()));
    if (shaders.getFeatures().has(Features3D::kContours)) {
        contourShader = shaders.get("contour3d");
        librarySurfaces.push_back(*contourShader);
    }

    if (shaders.getFeatures().has(Features3D::kWireframes)) {
        wireShader = shaders.get("wire3d");
        librarySurfaces.push_back(*wireShader);
    }

    for (const auto& [name, package] : Shaders3D::kSurfaces) {
        if (!shaders.getFeatures().findMissingPackage(package)) {
            librarySurfaces.push_back(shaders.get(package));
        }
    }

    tilesShader = shaders.get("shadowtiles3d");
    tilesShader->prepare(device);
    if (computesClusters) {
        clustersShader = shaders.get("clusters3d");
        clustersShader->prepare(device);
    }

    if (MeshDeformation3D::preskins(device.getGpu().getCapabilities()) && !shaders.getFeatures().findMissingPackage(kPreskinProgram)) {
        graphics::Shader shader = shaders.get(kPreskinProgram);
        shader.prepare(device);
        preskinProgram.emplace(device, std::move(shader), kPreskinProgram);
    }

    if (deviceSupport.getTier() == Tier3D::Modern && cullsCopies(device.getGpu().getCapabilities())) {
        graphics::Shader shader = shaders.get("culling3d");
        shader.prepare(device);
        for (const std::string_view name : kCullingPrograms) {
            cullingPrograms.emplace_back(device, shader, name);
        }
    }

    exposureShader = shaders.get("exposure3d");
    for (const std::string_view name : kBuiltInToneMappings) {
        graphics::Shader& tone = toneMappings.find(name)->second->value;
        tone = shaders.get(std::format("tone3d-{}", name));
        tone.prepare(device);
    }

    exposureShader->prepare(device);
    if (device.getGpu().getCapabilities().multisampledTextures) {
        resolveShader = shaders.get("resolve3d");
        resolveShader->prepare(device);
    }

    loadLtcTable();
}

// The table splits into its two layers of floats, the inverse matrices and the amplitudes, which lit surfaces blend between the cells themselves, so the table takes no texture unit of their own: a storage buffer on the modern tier, and the first rows of the data image of each view on the portable tier.
void Renderer3D::State::loadLtcTable() {
    const std::span<const std::uint8_t> table = core::EmbeddedFiles::getLtcTable();
    constexpr std::size_t kCells = static_cast<std::size_t>(kLtcSide) * kLtcSide;
    constexpr std::size_t kCellHalves = 8;
    ltcCells.assign(kCells * kCellHalves, 0.0F);
    for (std::size_t cell = 0; cell < kCells; ++cell) {
        for (std::size_t half = 0; half < kCellHalves; ++half) {
            std::uint16_t bits = 0;
            std::memcpy(&bits, table.data() + (cell * kCellHalves + half) * sizeof(bits), sizeof(bits));
            const std::size_t layer = half / 4;
            ltcCells[(layer * kCells + cell) * 4 + half % 4] = math::HalfFloat::toFloat(bits);
        }
    }

    if (deviceSupport.getTier() == Tier3D::Modern) {
        ltcBuffer = device.createBuffer(std::as_bytes(std::span(ltcCells)), {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Immutable, .label = "haylen-ltc3d-table"});
    }

    linearSampler = device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = true});
}

// The screen covers the visible area of the frame, and a capture its whole image.
math::Rect2D Renderer3D::State::getDestination(std::size_t destination) const {
    if (destination == 0) {
        return composer.getViewport().getPixelRect();
    }

    const math::Vec2 size = composer.getCaptureTarget(destination).getSize();
    return {0.0F, 0.0F, size.x, size.y};
}

// A world takes the buffer it had in earlier frames, or a new one.
void Renderer3D::State::claimBuffer(View& view) {
    for (std::size_t index = 0; index < buffers.size(); ++index) {
        WorldBuffer& candidate = buffers[index];
        if (!candidate.world.owner_before(view.world) && !view.world.owner_before(candidate.world)) {
            candidate.drawn = true;
            view.buffer = index;
            return;
        }
    }

    view.buffer = buffers.size();
    buffers.push_back({.world = view.world, .buffer = {}, .capacity = 0, .drawn = true});
}

// The first view on the screen that draws a world draws the depth that something asked the world for, or its first view without one there, such as the first eye of a headset, so the depth stays with one camera while the app keeps its views.
void Renderer3D::State::chooseSceneDepths() {
    for (std::size_t buffer = 0; buffer < buffers.size(); ++buffer) {
        if (!buffers[buffer].drawn) {
            continue;
        }

        View* chosen = nullptr;
        for (std::size_t index = 0; index < viewCount; ++index) {
            View& view = views[index];
            const bool shows = view.buffer == buffer && !view.picks && !view.prepares && !view.probeFace && view.capture == 0;
            if (shows && (chosen == nullptr || (view.onScreen && !chosen->onScreen))) {
                chosen = &view;
            }
        }

        if (chosen == nullptr) {
            continue;
        }

        std::shared_ptr<SceneDepth3D> asked = buffers[buffer].world.lock()->takeSceneDepthRequest();
        if (asked && !deviceSupport.drawsSceneDepth()) {
            degradations.add(Degradation3D::Kind::SceneDepth, 1, deviceSupport.getReason(Degradation3D::Kind::SceneDepth));
            continue;
        }

        chosen->sceneDepth = std::move(asked);
    }
}

// A camera that names no color format takes the one of the device, and one that names a format the device does not draw into raises.
gpu::Device::PixelFormat Renderer3D::State::chooseFormat(const Camera3D& camera) const {
    if (!camera.colorFormat) {
        return deviceSupport.getColorFormat();
    }

    Camera3D::checkColorFormat(*camera.colorFormat);
    if (!deviceSupport.drawsLight(*camera.colorFormat)) {
        throw std::invalid_argument(std::format("This device draws no 3D views into \"{}\". Leave the color format of the camera unset for the format the device draws, \"{}\".", core::EnumNames<gpu::Device::PixelFormat>::name(*camera.colorFormat), core::EnumNames<gpu::Device::PixelFormat>::name(deviceSupport.getColorFormat())));
    }

    return *camera.colorFormat;
}

// The image of a view keeps its size, its format and its samples while the view does, so a frame that draws what the frame before drew makes nothing. A view that weighs its samples keeps them for the pass that resolves them, with a depth of its own that lives only inside the pass of a view that clears, and the samples of a view that the hardware resolves live only inside its pass when it clears, which a tile GPU keeps in the memory of its tiles. A view that keeps what it drew before keeps its samples and its depth too, and a view that keeps the light that its blended surfaces add holds it in a second color, which its blended surfaces draw in a pass of their own.
void Renderer3D::State::prepareTarget(View& view) {
    const bool cleared = view.camera.clear != Camera3D::Clear::None && !view.split && view.untonedDraws == 0;
    const bool weighted = view.samples > 1 && deviceSupport.weighsSamples(view.samples, view.format);
    degradations.add(Degradation3D::Kind::SampleResolve, view.samples > 1 && !weighted ? 1 : 0, deviceSupport.getReason(Degradation3D::Kind::SampleResolve), core::Log::Level::Info);
    const bool memoryless = view.samples > 1 && !weighted && cleared;
    const bool transientDepth = weighted && cleared;
    const std::size_t colors = 1 + (view.blendsAdded ? 1U : 0U) + (view.untonedDraws > 0 ? 1U : 0U);
    const bool kept = view.target.isValid() && view.target.getWidth() == view.width && view.target.getHeight() == view.height && view.target.getOptions().samples == view.samples && view.targetFormat == view.format && view.targetDepthFormat == view.depthFormat && view.target.getOptions().memoryless == memoryless && view.weighted == weighted && view.transientDepth == transientDepth && view.target.getColorCount() == colors;
    if (kept) {
        return;
    }

    view.weighted = weighted;
    view.transientDepth = transientDepth;
    view.targetFormat = view.format;
    view.targetDepthFormat = view.depthFormat;
    std::vector<gpu::Device::PixelFormat> formats(colors, view.format);
    if (!weighted) {
        view.sampleDepth = {};
        view.target = device.createRenderTarget(view.width, view.height, {.filter = graphics::Texture::Filter::Nearest}, {.colors = std::move(formats), .depthFormat = view.depthFormat, .samples = view.samples, .memoryless = memoryless, .announcesLoss = false});
        return;
    }

    view.target = device.createRenderTarget(view.width, view.height, {.filter = graphics::Texture::Filter::Nearest}, {.colors = std::move(formats), .samples = view.samples, .announcesLoss = false});
    view.sampleDepth = device.makeImage({.width = view.width, .height = view.height, .sampleCount = view.samples, .format = view.depthFormat, .kind = gpu::Device::ImageKind::DepthStencil, .transient = transientDepth, .label = "haylen-view3d-depth"});
}

// A view keeps the light that its blended surfaces and effects add where its camera clears only its depth, and lets its transmissive surfaces read the light behind them on a device that samples the depth images it draws into. Either one draws the surfaces of the view in more than one pass, as weighted transparency and clouds of splats do, and the images of a pair of eyes follow them.
void Renderer3D::State::measureSurfaces(View& view) {
    // A debug view shows what one pass over its G-buffer finds, so it takes no steps for the light of its surfaces. Its depth holds a stencil only for caps.
    if (view.debugView != DebugView3D::None) {
        view.stencilDepth = !view.capDraws.empty();
        view.depthFormat = view.stencilDepth ? *deviceSupport.getStencilDepthFormat() : deviceSupport.getDepthFormat();
        view.weightedDraws = 0;
        view.softDraws = 0;
        view.untonedDraws = 0;
        view.blendsAdded = false;
        view.keepsAdded = false;
        view.transmits = false;
        view.split = false;
        return;
    }

    view.stencilDepth = deviceSupport.getStencilDepthFormat().has_value() && (view.stencilDraws > 0 || (view.stencilDepth && view.history));
    view.depthFormat = view.stencilDepth ? *deviceSupport.getStencilDepthFormat() : deviceSupport.getDepthFormat();
    const bool sorted = view.camera.transparency == Camera3D::Transparency::Weighted && !view.weighs;
    degradations.add(Degradation3D::Kind::Transparency, sorted ? view.blendedDraws : 0, deviceSupport.getReason(Degradation3D::Kind::Transparency));
    degradations.add(Degradation3D::Kind::Stencil, view.stencilDepth ? 0 : view.stencilDraws, deviceSupport.getReason(Degradation3D::Kind::Stencil));

    const bool depthOnly = view.camera.clear == Camera3D::Clear::Depth;
    view.blendsAdded = depthOnly && view.blendedDraws > 0;
    view.keepsAdded = view.blendsAdded || (depthOnly && view.postNeeds.added);
    if (view.keepsAdded) {
        constexpr std::array<std::string_view, 1> kAdditive{"additive"};
        if (const std::optional<std::string_view> missing = shaders.getFeatures().findMissing(kAdditive)) {
            throw std::invalid_argument(Features3D::describeMissing(*missing));
        }
    }

    const bool canTransmit = deviceSupport.getShadowFormat().has_value() && deviceSupport.samplesDepth();
    view.transmits = view.transmissiveDraws > 0 && canTransmit && !view.cells;
    view.split = view.weightedDraws > 0 || view.transmits || view.blendsAdded || view.splatDraws > 0;
    degradations.add(Degradation3D::Kind::Transmission, canTransmit ? 0 : view.transmissiveDraws, deviceSupport.getReason(Degradation3D::Kind::Transmission));
}

// A view whose camera names effects keeps a G-buffer of its size, a depth image and an image of normals and roughness of one sample, and the images of the light of the screen that its effects write, while an image that they do not write leaves. A view with transmissive surfaces keeps one too, whose depth they read to find where the light behind them comes from, on a device that samples the depth images it draws into. Where its effects read the motion, it keeps a second depth image for the frame before and the motion image, where the device draws half floats, and where they read the light of the frame before, an image of it. A view that makes any of them starts its history over.
void Renderer3D::State::prepareSurfaces(View& view) {
    // The second eye of a pair that draws in one pass of two views runs no step of its own between its surfaces and its output, and the first eye makes the images of its steps again when it starts or stops drawing both.
    if (view.eyeLayer == 1) {
        releaseSteps(view);
        return;
    }

    if (view.stepViews != getViews(view)) {
        releaseSteps(view);
        view.stepViews = getViews(view);
    }

    prepareShadingRates(view);
    prepareAntialiasing(view);
    prepareFrameData(view);
    preparePostEffects(view);
    prepareScreenShadows(view);
    prepareDebugView(view);
    if (!drawsGBuffer(view)) {
        return;
    }

    const int layers = getViews(view);
    const bool resized = view.surfaceWidth != view.width || view.surfaceHeight != view.height || view.surfaceViews != layers || view.surfaceDepthFormat != view.depthFormat;
    if (resized) {
        view.surfaceDepths = {};
        view.surfaceNormals = {};
        view.motion = {};
        view.previousLight = {};
        view.occlusion = {};
        view.reflections = {};
        view.indirect = {};
        view.surfaceWidth = view.width;
        view.surfaceHeight = view.height;
        view.surfaceViews = layers;
        view.surfaceDepthFormat = view.depthFormat;
    }

    bool made = false;
    // clang-format off
    const auto keep = [&](graphics::GpuObject<gpu::Device::Image>& image, bool wanted, gpu::Device::PixelFormat format, gpu::Device::ImageKind kind, std::string_view label) {
        if (!wanted || image.isValid()) {
            return;
        }

        image = device.makeImage({.type = layers > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat, .width = view.width, .height = view.height, .layers = layers, .format = format, .kind = kind, .label = label});
        made = true;
    };
    // clang-format on

    const bool motion = (view.needs.motion || view.antialiasingNeeds.motion || view.postNeeds.motion || view.debugView == DebugView3D::Velocity) && deviceSupport.drawsMotion();
    constexpr auto kTarget = gpu::Device::ImageKind::RenderTarget;
    keep(view.surfaceDepths[0], true, view.depthFormat, gpu::Device::ImageKind::DepthStencil, "haylen-gbuffer3d-depth");
    keep(view.surfaceDepths[1], motion, view.depthFormat, gpu::Device::ImageKind::DepthStencil, "haylen-gbuffer3d-depth");
    keep(view.surfaceNormals, true, ViewEffect3D::kNormalsFormat, kTarget, "haylen-gbuffer3d-normals");
    keep(view.motion, motion, ViewEffect3D::kMotionFormat, kTarget, "haylen-gbuffer3d-motion");
    keep(view.previousLight, view.needs.previousLight, ViewEffect3D::kLightFormat, kTarget, "haylen-history3d");
    keep(view.occlusion, !view.effects.empty() || view.screenShadowCount > 0, ViewEffect3D::kOcclusionFormat, kTarget, "haylen-occlusion3d");
    keep(view.reflections, view.outputs.reflections, ViewEffect3D::kLightFormat, kTarget, "haylen-reflections3d");
    keep(view.indirect, view.outputs.indirect, ViewEffect3D::kLightFormat, kTarget, "haylen-indirect3d");
    // Without motion the view keeps one depth image, which the G-buffer then draws into, and without effects that read the light of the frame before it keeps none of it.
    if (!motion) {
        view.motion = {};
        view.surfaceDepths[1] = {};
        view.depthIndex = 0;
    }

    if (!view.needs.previousLight) {
        view.previousLight = {};
    }

    if (view.effects.empty() && view.screenShadowCount == 0) {
        view.occlusion = {};
    }

    if (!view.outputs.reflections) {
        view.reflections = {};
    }

    if (!view.outputs.indirect) {
        view.indirect = {};
    }

    prepareScreenTexels();
    view.history = view.history && !resized && !made;
}

// A view whose camera asks for variable rate shading shades its tiles by the light that it drew in the frame before and the motion of its surfaces, so its G-buffer keeps both. The passes of the two eyes of a pair draw both at once, which takes no image of rates, the tiles and the panoramas of a capture and the faces of a probe draw few frames, and a debug view shows no light.
void Renderer3D::State::prepareShadingRates(View& view) {
    const bool asked = view.camera.variableRateShading && view.debugView == DebugView3D::None && view.eyeLayer == -1 && view.capture == 0 && !view.probeFace && !view.prepares;
    const ViewEffect3D::Support support = asked ? deviceSupport.getSupport(Degradation3D::Kind::VariableRateShading) : ViewEffect3D::Support{};
    const bool runs = support.state == ViewEffect3D::Support::State::Supported;
    degradations.add(Degradation3D::Kind::VariableRateShading, runs ? 0 : 1, support.reason, core::Log::Level::Info);
    if (!asked || !runs) {
        view.shadingRates = {};
        return;
    }

    if (!shadingRateProgram) {
        graphics::Shader shader = shaders.get("shadingrate3d");
        shader.prepare(device);
        shadingRateProgram.emplace(device, std::move(shader), "shadingrate3d");
    }

    view.coarse = true;
    view.needs.motion = true;
    view.needs.previousLight = true;
    view.shadingRates.prepare(device, view.width, view.height);
}

// The views that the app sees trace the paths of their cameras, while those that answer the engine, such as picks and the faces of reflection probes, draw their surfaces.
void Renderer3D::State::choosePaths(View& view, const Sight& sight) {
    const Camera3D& camera = *sight.camera;
    const bool asked = camera.pathTracing && view.debugView == DebugView3D::None && !sight.picks && !sight.prepares && !sight.probeFace && !sight.measuresWhole && !sight.cells;
    const ViewEffect3D::Support support = asked ? deviceSupport.getSupport(Degradation3D::Kind::PathTracing) : ViewEffect3D::Support{};
    view.traces = asked && support.state == ViewEffect3D::Support::State::Supported;
    view.pathRefusal = {};
    degradations.add(Degradation3D::Kind::PathTracing, asked && !view.traces ? 1 : 0, support.reason, core::Log::Level::Info);
    if (!view.traces) {
        view.tracer.reset();
        return;
    }

    if (sight.eye) {
        view.pathRefusal = "The views of two eyes trace no paths, since the head of the person moves in every frame. Give the path tracing to a camera of one view.";
    } else if (camera.obliquePlane) {
        view.pathRefusal = "A camera with an oblique plane traces no paths. Take the plane away from the camera that traces them.";
    } else if (!camera.clipPlanes.empty()) {
        view.pathRefusal = "A camera with clip planes traces no paths. Take the planes away from the camera that traces them.";
    }
}

// The scenes of the worlds whose views trace paths or see grids of light probes that follow them take what changed there, with the lights as each of those views sees them, and those of the others leave. The grids of a world take the lights and the sky as the first view that sees one of them does.
void Renderer3D::State::updateScenes() {
    std::string_view untracedReason;
    probeWorlds.clear();
    for (std::size_t index = 0; index < buffers.size(); ++index) {
        WorldBuffer& buffer = buffers[index];
        tracedLights.clear();
        const View* seer = nullptr;
        for (View& view : std::span(views).first(viewCount)) {
            if (view.traces && view.buffer == index) {
                view.lightList = tracedLights.size();
                tracedLights.push_back(getLights(view));
            }

            if (view.seesLiveProbes && view.buffer == index && seer == nullptr) {
                seer = &view;
            }
        }

        const std::size_t probeLights = tracedLights.size();
        if (seer != nullptr) {
            tracedLights.push_back(getLights(*seer));
        }

        if (!buffer.drawn || tracedLights.empty()) {
            buffer.scene.reset();
            continue;
        }

        if (!traceMeshes) {
            traceMeshes.emplace(device, jobs);
        }

        if (!buffer.scene) {
            buffer.scene = std::make_unique<TraceScene3D>(device, composer, jobs, shaders, *traceMeshes);
            buffer.sceneNumber = ++scenesMade;
        }

        const std::shared_ptr<RenderWorld3D> world = buffer.world.lock();
        buffer.scene->update(*world, tracedLights, seer != nullptr ? buffer.tracedChanged : buffer.changed, seer != nullptr, frame);
        if (seer != nullptr) {
            LiveProbes3D::World& probed = probeWorlds.emplace_back(LiveProbes3D::World{.address = world.get(), .scene = buffer.scene.get(), .number = buffer.sceneNumber, .lightList = probeLights, .irradiance = seer->lights.irradiance, .surroundings = LiveProbes3D::addSurroundings(seer->lights.irradiance, getLights(*seer))});
            if (seer->environment) {
                const EnvironmentBaker3D::Bake& bake = *seer->environment;
                probed.sky = LiveProbes3D::Sky{.cube = bake.cube, .turn = getSkyTurn(seer->environmentRotation), .light = seer->ambientIntensity * bake.light, .level = static_cast<float>(bake.levels - 1) * 0.5F, .revision = bake.revision};
            }

            untracedReason = buffer.scene->getState() == TraceScene3D::State::Unsupported ? std::string_view(buffer.scene->getReason()) : untracedReason;
        }
    }

    lightProbeGrids.planRays(probeWorlds, quality.lightProbes.raysPerFrame, !appShown);
    stats.lightProbeRays = static_cast<std::size_t>(lightProbeGrids.getRayCount());
    degradations.add(Degradation3D::Kind::LightProbeGridRays, lightProbeGrids.countUntraced(), untracedReason, core::Log::Level::Info);

    if (traceMeshes) {
        traceMeshes->collect(frame);
    }
}

// The view shows its paths from the frame that gives every pixel a sample, and its surfaces until then.
void Renderer3D::State::planPaths(View& view, const WorldBuffer& buffer) {
    if (!view.traces) {
        return;
    }

    if (!pathPrograms) {
        pathPrograms.emplace(device, shaders);
    }

    if (!view.tracer) {
        view.tracer = std::make_unique<PathTracer3D>(device, ltcCells);
    }

    PathTracer3D::Frame planned{
        .options = *view.camera.pathTracing,
        .scene = *buffer.scene,
        .lightList = view.lightList,
        .viewMatrix = view.viewMatrix,
        .projection = view.steadyProjection,
        .nearPlane = view.camera.nearPlane,
        .width = view.width,
        .height = view.height,
        .layers = view.camera.layers,
        .refusal = view.pathRefusal,
        .worldChanged = buffer.changed,
        .gpuTime = gpuTime,
        .interval = frameInterval,
    };
    if (view.environment) {
        const EnvironmentBaker3D::Bake& bake = *view.environment;
        planned.sky = PathTracer3D::Sky{.cube = bake.cube, .turn = getSkyTurn(view.environmentRotation), .diffuse = view.ambientIntensity * bake.light, .reflected = bake.reflectionIntensity, .lastLevel = bake.levels - 1, .number = bake.number, .revision = bake.steadyRevision};
    }

    view.tracer->update(*pathPrograms, planned);
    if (view.tracer->startedOver() && view.capture == 0) {
        view.skyTime = buffer.time;
    }

    view.traced = view.tracer->shows() ? buffer.scene.get() : nullptr;
    const PathTracing3D::Progress& progress = view.tracer->getProgress();
    degradations.add(Degradation3D::Kind::PathTracing, progress.state == PathTracing3D::State::Unsupported ? 1 : 0, progress.reason, core::Log::Level::Info);
}

// Whether the image of the paths shows the surface of the draw, so the view draws only its depth.
bool Renderer3D::State::showsPaths(const View& view, const Draw& draw, const Material3D& material) noexcept {
    return view.traced != nullptr && draw.part == Part::Surface && view.traced->replaces(draw.place, material);
}

// The image lies over the background, with the depth of the opaque surfaces that it shows, so what the view draws after it stands among them.
void Renderer3D::State::drawPaths(const View& view, Applied& applied) {
    drawDepthSurfaces(view, Queue::Mask, getViewBits(view), true, true);
    view.tracer->draw(*pathPrograms, {.format = view.format, .depthFormat = view.depthFormat, .samples = view.samples, .exposure = view.exposure, .compresses = view.compresses, .fitsGamut = view.unsignedLight, .lights = view.lightsBuffer.getGpuBuffer(), .fogCells = getFogCells(view)});
    ++stats.drawCalls;
    ++stats.pipelineChanges;
    applied = {};
}

// The images of the steps between the surfaces of a view and its output leave, and the next frame that needs them makes them again.
void Renderer3D::State::releaseSteps(View& view) {
    view.cleared = {};
    view.post = {};
    view.lens = {};
    view.display = {};
    view.antialiased = {};
    view.reactive = {};
    view.colors = {};
    view.scaled = {};
    view.shadingRates = {};
}

// An image of a step between the surfaces of a view and its output holds one layer, or a layer for each eye of a view of two eyes, which the steps draw in passes of two views.
graphics::GpuObject<gpu::Device::Image> Renderer3D::State::makeStepImage(const View& view, int width, int height, gpu::Device::PixelFormat format, std::string_view label) {
    const int layers = getViews(view);
    const gpu::Device::TextureType type = layers > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    return device.makeImage({.type = type, .width = width, .height = height, .layers = layers, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .label = label});
}

// Every effect that the camera names must be connected.
void Renderer3D::State::checkEffects(const Camera3D& camera) const {
    for (const std::string& name : camera.effects) {
        const auto found = effects.find(name);
        if (found == effects.end() || !found->second->isConnected()) {
            throw std::invalid_argument(std::format("No effect of 3D views has the name \"{}\". Add the effect with \"addEffect\" before a camera names it.", name));
        }
    }
}

// The tone mapping that the camera names must be connected and not blocked, since a view has no other way to show its light.
void Renderer3D::State::checkToneMapping(const Camera3D& camera) const {
    const auto found = toneMappings.find(camera.post.toneMapping);
    if (found == toneMappings.end() || !found->second->isConnected()) {
        throw std::invalid_argument(std::format("No tone mapping of 3D views has the name \"{}\". Add the tone mapping with \"addToneMapping\" before a camera names it.", camera.post.toneMapping));
    }

    if (found->second->isBlocked()) {
        throw std::invalid_argument(std::format("The tone mapping of 3D views \"{}\" is blocked. Unblock its connection before a camera names it.", camera.post.toneMapping));
    }
}

template <typename Work> void Renderer3D::State::captureInto(const graphics::RenderTarget& target, math::Color clear, const Work& work) {
    composer.beginCapture(target, clear);
    try {
        work();
    } catch (...) {
        composer.endCapture();
        throw;
    }

    composer.endCapture();
}

template <typename Value> core::Connection Renderer3D::State::connect(typename Registration<Value>::Registry& registry, std::string name, Value value, core::Lifetime owner, std::string_view kind) {
    auto entry = std::make_shared<Registration<Value>>();
    entry->registry = &registry;
    entry->name = std::move(name);
    entry->value = std::move(value);
    entry->owner = std::move(owner);
    if (!core::NameSuccession::join(registry, entry)) {
        throw std::invalid_argument(std::format("Another {} of 3D views already has the name \"{}\". Give the {} another name.", kind, entry->name, kind));
    }

    return core::Connection(std::weak_ptr<core::Connection::Link>(entry));
}

// How the effects and the antialiasings run on the device, for the views and the capabilities alike: what each one says for itself, or that it does not run where it reads images of the view that the device cannot give it.
ViewEffect3D::Support Renderer3D::State::measureEffect(const ViewEffect3D& effect) const {
    ViewEffect3D::Support support = effect.getSupport(deviceSupport.getTier(), device.getGpu().getCapabilities());
    if (support.state != ViewEffect3D::Support::State::Unsupported && !deviceSupport.samplesDepth()) {
        return {.state = ViewEffect3D::Support::State::Unsupported, .reason = "It reads the G-buffer of the view, whose surfaces need their depth, and this device samples no depth image of the format of 3D views."};
    }

    return support;
}

PostEffect3D::Support Renderer3D::State::measurePostEffect(const PostEffect3D& effect) const {
    const gpu::Device::Capabilities& capabilities = device.getGpu().getCapabilities();
    PostEffect3D::Support support = effect.getSupport(deviceSupport.getTier(), capabilities);
    const PostEffect3D::Needs needs = effect.getNeeds(deviceSupport.getTier(), capabilities);
    const bool readsGBuffer = needs.depth || needs.normals || needs.motion;
    if (support.state != PostEffect3D::Support::State::Unsupported && readsGBuffer && !deviceSupport.samplesDepth()) {
        return {.state = PostEffect3D::Support::State::Unsupported, .reason = "It reads the G-buffer of the view, whose surfaces need their depth, and this device samples no depth image of the format of 3D views."};
    }

    if (support.state != PostEffect3D::Support::State::Unsupported && needs.motion && !deviceSupport.drawsMotion()) {
        return {.state = PostEffect3D::Support::State::Unsupported, .reason = "It reads the motion of the view, and this device draws no image of the format of motion."};
    }

    return support;
}

Antialiasing3D::Support Renderer3D::State::measureAntialiasing(const Antialiasing3D& antialiasing) const {
    const gpu::Device::Capabilities& capabilities = device.getGpu().getCapabilities();
    Antialiasing3D::Support support = antialiasing.getSupport(deviceSupport.getTier(), capabilities);
    if (support.state == Antialiasing3D::Support::State::Unsupported) {
        return support;
    }

    const Antialiasing3D::Needs needs = antialiasing.getNeeds(deviceSupport.getTier(), capabilities);
    if (needs.motion && !deviceSupport.samplesDepth()) {
        return {.state = Antialiasing3D::Support::State::Unsupported, .reason = "It follows the motion of the surfaces of the view, which needs their depth, and this device samples no depth image of the format of 3D views."};
    }

    if (needs.motion && !deviceSupport.drawsMotion()) {
        return {.state = Antialiasing3D::Support::State::Unsupported, .reason = "It follows the motion of the surfaces of the view, and this device draws no image of the format of motion."};
    }

    const gpu::Device::FormatSupport& mask = capabilities.getFormat(kRevealageFormat);
    if (needs.reactive && !(mask.render && mask.blend)) {
        return {.state = Antialiasing3D::Support::State::Unsupported, .reason = "It reads the reactive mask of the view, which its blended surfaces draw into an image of one byte with blending, and this device blends no such image."};
    }

    return support;
}

// The view takes the effects that its camera names in their order, past those whose connection is blocked and those that the device cannot run, as it runs none where it samples no depth image of the views, and gathers what they read and write. The log says once for each effect when it runs another way or not at all on the device.
// The names of the effects come from the camera that the view keeps for the frame, which the debug groups of the effects name.
void Renderer3D::State::findEffects(View& view) {
    view.effects.clear();
    view.effectNames.clear();
    view.needs = {};
    view.outputs = {};
    const gpu::Device::Capabilities& capabilities = device.getGpu().getCapabilities();
    for (const std::string& name : view.camera.effects) {
        const EffectEntry& entry = *effects.find(name)->second;
        if (entry.blocked) {
            continue;
        }

        const ViewEffect3D& effect = *entry.value;
        const ViewEffect3D::Support support = measureEffect(effect);
        if (support.state != ViewEffect3D::Support::State::Supported) {
            noteSupport(Degradation3D::Kind::Effect, "effect", name, support.state == ViewEffect3D::Support::State::Fallback, support.reason);
        }

        if (support.state == ViewEffect3D::Support::State::Unsupported) {
            continue;
        }

        const ViewEffect3D::Needs needs = effect.getNeeds(deviceSupport.getTier(), capabilities);
        const ViewEffect3D::Outputs outputs = effect.getOutputs(deviceSupport.getTier(), capabilities);
        view.needs.motion = view.needs.motion || needs.motion;
        view.needs.previousLight = view.needs.previousLight || needs.previousLight;
        view.outputs.occlusion = static_cast<gpu::Device::ColorMask>(static_cast<std::uint8_t>(view.outputs.occlusion) | static_cast<std::uint8_t>(outputs.occlusion));
        view.outputs.reflections = view.outputs.reflections || outputs.reflections;
        view.outputs.indirect = view.outputs.indirect || outputs.indirect;
        view.effects.push_back(entry.value);
        view.effectNames.push_back(name);
    }
}

// An effect or an antialiasing that runs another way or not at all on the device joins what the frame draws with less, and the log says so once.
void Renderer3D::State::noteSupport(Degradation3D::Kind kind, std::string_view subject, std::string_view name, bool runs, std::string_view reason) {
    if (degradations.count(kind, name, 1, reason)) {
        core::Log::warning("The {} of 3D views \"{}\" {} on this device. {}", subject, name, runs ? "runs another way" : "does not run", reason);
    }
}

// The antialiasing that the camera names must be connected, since a view would otherwise show edges that the camera asked to smooth, and it must upscale where the upscaling of the camera asks for it.
void Renderer3D::State::checkAntialiasing(const Camera3D& camera) const {
    if (camera.antialiasing.empty()) {
        if (camera.upscaling == Camera3D::Upscaling::Temporal) {
            throw std::invalid_argument("The upscaling \"temporal\" of a 3D camera gathers the samples of its antialiasing, and the camera names none. Set its \"antialiasing\" to \"temporal\", or name another upscaling.");
        }

        return;
    }

    const auto found = antialiasings.find(camera.antialiasing);
    if (found == antialiasings.end() || !found->second->isConnected()) {
        throw std::invalid_argument(std::format("No antialiasing of 3D views has the name \"{}\". Add the antialiasing with \"addAntialiasing\" before a camera names it.", camera.antialiasing));
    }

    const bool upscales = !found->second->blocked && found->second->value->getNeeds(deviceSupport.getTier(), device.getGpu().getCapabilities()).upscales;
    if (camera.upscaling == Camera3D::Upscaling::Temporal && !found->second->blocked && !upscales) {
        throw std::invalid_argument(std::format("The antialiasing \"{}\" does not take a 3D view to the size of its area, which the upscaling \"temporal\" of its camera asks for. Name an antialiasing that does, such as \"temporal\", or another upscaling.", camera.antialiasing));
    }
}

// Whether the antialiasing that the camera names gathers samples over frames through a jitter, so a view of the camera that names no samples draws one in each pixel.
bool Renderer3D::State::gathersSamples(const Camera3D& camera) const {
    if (camera.antialiasing.empty()) {
        return false;
    }

    const AntialiasingEntry& entry = *antialiasings.find(camera.antialiasing)->second;
    return !entry.blocked && entry.value->getNeeds(deviceSupport.getTier(), device.getGpu().getCapabilities()).jitter;
}

// The view takes the antialiasing that its camera names, unless its connection is blocked, the device cannot run it, or it follows the motion of the G-buffer on a device that samples no depth image of the views. The log says once for each antialiasing when it does not run on the device.
void Renderer3D::State::findAntialiasing(View& view, const Camera3D& camera) {
    view.antialiasing.reset();
    view.antialiasingNeeds = {};
    if (camera.antialiasing.empty()) {
        return;
    }

    const AntialiasingEntry& entry = *antialiasings.find(camera.antialiasing)->second;
    if (entry.blocked) {
        return;
    }

    const Antialiasing3D::Support support = measureAntialiasing(*entry.value);
    if (support.state != Antialiasing3D::Support::State::Supported) {
        noteSupport(Degradation3D::Kind::Antialiasing, "antialiasing", camera.antialiasing, support.state == Antialiasing3D::Support::State::Fallback, support.reason);
    }

    if (support.state == Antialiasing3D::Support::State::Unsupported) {
        return;
    }

    view.antialiasing = entry.value;
    view.antialiasingNeeds = entry.value->getNeeds(deviceSupport.getTier(), device.getGpu().getCapabilities());
}

// Each pixel of jitter moves the view by two pixels of the range from -1 to 1, scaled by w so it holds at every depth, as the jitter of a camera does: the rows of clip space along x and y take the jitter times the row of w.
math::Mat4 Renderer3D::State::applyJitter(const math::Mat4& projection, math::Vec2 jitter, int width, int height) noexcept {
    const float shiftX = 2.0F * jitter.x / static_cast<float>(width);
    const float shiftY = -2.0F * jitter.y / static_cast<float>(height);
    math::Mat4 jittered = projection;
    for (std::size_t column = 0; column < 4; ++column) {
        jittered.values[column * 4] += shiftX * projection.values[column * 4 + 3];
        jittered.values[column * 4 + 1] += shiftY * projection.values[column * 4 + 3];
    }

    return jittered;
}

// A view draws a G-buffer when its effects or the volumes and planar shadows of its lights read it, its soft or transmissive surfaces read its depth, its antialiasing follows the motion of its surfaces, an effect of its lens reads their depth, it measures the anchors of its camera, it draws the depth that the GPU simulates with, it shades its tiles at rates of their own or it shows a debug view.
bool Renderer3D::State::drawsGBuffer(const View& view) noexcept {
    return view.debugView != DebugView3D::None || view.softDraws > 0 || view.transmits || !view.effects.empty() || view.screenShadowCount > 0 || view.antialiasingNeeds.motion || view.antialiasingNeeds.reactive || view.postNeeds.depth || view.postNeeds.normals || view.postNeeds.motion || view.anchorCamera != nullptr || view.sceneDepth || !view.outlineDraws.empty() || view.debugTests || view.coarse;
}

// Every effect of the post chain that the camera names must be connected and take the settings that the camera gives it.
void Renderer3D::State::checkPostEffects(const Camera3D& camera) const {
    for (const Camera3D::PostEffect& effect : camera.post.effects) {
        const auto found = postEffects.find(effect.name);
        if (found == postEffects.end() || !found->second->isConnected()) {
            throw std::invalid_argument(std::format("No effect of the lens of 3D views has the name \"{}\". Add the effect with \"addPostEffect\" before a camera names it.", effect.name));
        }

        try {
            found->second->value->checkSettings(effect.settings);
        } catch (const std::invalid_argument& error) {
            throw std::invalid_argument(std::format("The camera gives the effect \"{}\" settings that it refuses. {}", effect.name, error.what()));
        }
    }
}

// The view takes the effects that the parts of its world give it and then those of the lens that its camera names in their order, with the names of its own copy of the camera, which last as long as the view, past those whose connection is blocked.
void Renderer3D::State::findPostEffects(View& view, const RenderWorld3D::View& shown) {
    view.postEffects.clear();
    view.postEntries.clear();
    view.partEffects.clear();
    view.partEntries.clear();
    view.postNeeds = {};
    view.displays = false;
    view.runsOutput = false;
    view.masksLight = false;
    view.masksColors = false;

    // The view points at the entries, so all of them stand before the first one joins.
    view.world->gatherEffects(shown, view.partEffects);
    for (const RenderWorld3D::Part::Effect& effect : view.partEffects) {
        view.partEntries.push_back({.name = std::string(effect.name)});
    }

    for (std::size_t index = 0; index < view.partEffects.size(); ++index) {
        addPostEffect(view, view.partEntries[index], view.partEffects[index].value);
    }

    for (const Camera3D::PostEffect& effect : view.camera.post.effects) {
        const PostEffectEntry& entry = *postEffects.find(effect.name)->second;
        if (!entry.blocked) {
            addPostEffect(view, effect, entry.value);
        }
    }

    // A view whose antialiasing keeps its colors draws its output into the images of its display, which the image of its colors copies.
    view.displays = view.displays || (view.antialiasing && view.antialiasingNeeds.color);
}

// Leaves out an effect that the device cannot run and one that reads the depth of the surfaces on a device that samples no depth image of the views. The log says once for each effect when it does not run as itself.
void Renderer3D::State::addPostEffect(View& view, const Camera3D::PostEffect& effect, const std::shared_ptr<PostEffect3D>& value) {
    PostEffect3D::Support support = measurePostEffect(*value);
    const PostEffect3D::Needs needs = value->getNeeds(deviceSupport.getTier(), device.getGpu().getCapabilities());
    if (support.state != PostEffect3D::Support::State::Unsupported && effect.mask && !deviceSupport.samplesDepth()) {
        support = {.state = PostEffect3D::Support::State::Unsupported, .reason = "The camera gives it a mask, which tells the surfaces in sight by the depth of the view, and this device samples no depth image of the format of 3D views."};
    }

    if (support.state != PostEffect3D::Support::State::Supported) {
        noteSupport(Degradation3D::Kind::PostEffect, "effect of the lens", effect.name, support.state == PostEffect3D::Support::State::Fallback, support.reason);
    }

    if (support.state == PostEffect3D::Support::State::Unsupported) {
        return;
    }

    view.postNeeds.depth = view.postNeeds.depth || needs.depth || effect.mask.has_value();
    view.postNeeds.normals = view.postNeeds.normals || needs.normals;
    view.postNeeds.motion = view.postNeeds.motion || needs.motion;
    view.postNeeds.added = view.postNeeds.added || needs.added;
    view.postNeeds.probeLight = view.postNeeds.probeLight || needs.probeLight;
    const PostEffect3D::Stage stage = value->getStage();
    const bool shown = stage == PostEffect3D::Stage::Display || stage == PostEffect3D::Stage::Output;
    view.displays = view.displays || shown;
    view.runsOutput = view.runsOutput || stage == PostEffect3D::Stage::Output;
    view.masksLight = view.masksLight || (effect.mask && !shown);
    view.masksColors = view.masksColors || (effect.mask && shown);
    view.postEffects.push_back(value);
    view.postEntries.push_back(&effect);
}

// The images that the effects of the scene and the lens write into keep while the light that they draw holds its size and format, and leave with the effects. The two share their images while they draw at one size. A view that keeps the light that only its effects add starts it as an image of its own.
void Renderer3D::State::preparePostEffects(View& view) {
    bool scene = false;
    bool lens = false;
    for (const std::shared_ptr<PostEffect3D>& effect : view.postEffects) {
        scene = scene || effect->getStage() == PostEffect3D::Stage::Scene;
        lens = lens || effect->getStage() == PostEffect3D::Stage::Lens;
    }

    const std::size_t lit = view.masksLight ? 3 : 2;
    const std::size_t shared = scene || (lens && !view.upscales) ? lit : 0;
    const std::size_t enlarged = lens && view.upscales ? lit : 0;
    const std::size_t shown = !view.displays ? 0 : view.masksColors ? 3 : 2;
    const bool startsAdded = view.keepsAdded && !view.blendsAdded;
    keepStepImages(view, view.cleared, {.count = startsAdded ? 1U : 0U, .width = view.width, .height = view.height, .format = view.format}, "haylen-added3d");
    keepStepImages(view, view.post, {.count = shared, .adds = view.keepsAdded, .width = view.width, .height = view.height, .format = view.format}, "haylen-post3d", "haylen-post3d-added");
    keepStepImages(view, view.lens, {.count = enlarged, .adds = view.keepsAdded, .width = view.lightWidth, .height = view.lightHeight, .format = view.format}, "haylen-post3d", "haylen-post3d-added");
    keepStepImages(view, view.display, {.count = shown, .adds = view.keepsAdded, .width = view.areaWidth, .height = view.areaHeight, .format = deviceSupport.getColorFormat()}, "haylen-display3d", "haylen-display3d-added");
}

// The images of a step stay while they are what the step asks for, which it returns, and a step that asks for none keeps none.
bool Renderer3D::State::keepStepImages(const View& view, StepImages& images, const StepImages::Shape& asked, std::string_view label, std::string_view addedLabel) {
    const StepImages::Shape shape = asked.count == 0 ? StepImages::Shape{} : asked;
    if (images.shape == shape) {
        return true;
    }

    images = {.shape = shape};
    for (std::size_t index = 0; index < shape.count; ++index) {
        images.light[index] = makeStepImage(view, shape.width, shape.height, shape.format, label);
        if (shape.adds) {
            images.added[index] = makeStepImage(view, shape.width, shape.height, shape.format, addedLabel);
        }
    }

    return false;
}

// The images that the effects of a stage write into.
const Renderer3D::State::StepImages& Renderer3D::State::getStageImages(const View& view, PostEffect3D::Stage stage) noexcept {
    if (stage == PostEffect3D::Stage::Display || stage == PostEffect3D::Stage::Output) {
        return view.display;
    }

    return stage == PostEffect3D::Stage::Lens && view.upscales ? view.lens : view.post;
}

// The colors of a view whose antialiasing keeps them land in an image of their own as the composite lands them on a clear destination, encoded for the display where no effect of the output encoded them, before any canvas or GUI draws over the view.
void Renderer3D::State::keepColors(const View& view) {
    if (!view.colors.isValid()) {
        return;
    }

    preparePresentShader();
    const bool encodes = !view.runsOutput && view.camera.outputColorSpace != graphics::Texture::ColorSpace::Linear;
    const bool adds = encodes && view.additive.isValid();
    gpu::Device::Bindings bindings;
    bindings.textures[0] = view.light;
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    if (adds) {
        bindings.textures[1] = view.additive;
        bindings.samplers[1] = bindings.samplers[0];
    }

    constexpr std::array<std::string_view, 1> kAdditive{"additive"};
    const std::span<const std::string_view> features = adds ? std::span<const std::string_view>(kAdditive) : std::span<const std::string_view>();
    const int passViews = getViews(view);
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(device, *presentShader, adds ? 1 : 0, "present3d", features, deviceSupport.getColorFormat(), gpu::Device::ColorMask::All, passViews);
    const PresentBlock block{.settings = {0.0F, 0.0F, encodes ? 1.0F : 0.0F, 0.0F}, .area = {0.0F, 0.0F, static_cast<float>(view.areaWidth), static_cast<float>(view.areaHeight)}, .display = {view.peak, view.wideGamut ? 1.0F : 0.0F, 0.0F, 0.0F}};
    const gpu::Device::ColorAttachment colors{.image = view.colors.get(), .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(device, composer, colors, view.areaWidth, view.areaHeight, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-colors3d-pass", passViews);
    ++stats.passes;
}

// A view with effects of the display draws its output into the first image of its display as linear colors of the display, which its effects of the display take, then encodes them into the other image for its effects of the output, and the composite copies the colors that the last effect returned into the destination. A view that keeps added light draws it alone into the images of its added light too, which the effects take as they take the added light of the lens, so the encoding and the copy take it apart from the colors that the surfaces cover. A view of two eyes tones the light of each eye into its layer, and its effects and its encoding draw both eyes at once in passes of two views.
void Renderer3D::State::drawDisplay(View& view) {
    if (!view.displays) {
        return;
    }

    const int passViews = getViews(view);
    const gpu::Device::Bindings bindings = makeOutputBindings(view);
    OutputBlock block = makeOutputBlock(view);
    block.settings = {0.0F, 0.0F, block.settings[2], 1.0F};
    block.area = {0.0F, 0.0F, static_cast<float>(view.areaWidth), static_cast<float>(view.areaHeight)};
    const gpu::Device::ColorTarget target{.format = deviceSupport.getColorFormat(), .writeMask = gpu::Device::ColorMask::All};
    const gpu::Device::Pipeline tone = getOutputPipeline(target, 1, false, view.tone->value, getOutputVariant(view));
    const bool adds = view.additive.isValid();
    for (int layer = 0; layer < passViews; ++layer) {
        block.settings[3] = 1.0F;
        block.display[2] = static_cast<float>(layer);
        const gpu::Device::ColorAttachment shown{.image = view.display.light[0].get(), .layer = layer, .load = gpu::Device::Load::DontCare};
        ScreenPass3D::draw(device, composer, shown, view.areaWidth, view.areaHeight, tone, bindings, std::as_bytes(std::span(&block, 1)), "haylen-display3d-pass");
        if (adds) {
            block.settings[3] = 2.0F;
            const gpu::Device::ColorAttachment added{.image = view.display.added[0].get(), .layer = layer, .load = gpu::Device::Load::DontCare};
            ScreenPass3D::draw(device, composer, added, view.areaWidth, view.areaHeight, tone, bindings, std::as_bytes(std::span(&block, 1)), "haylen-display3d-added-pass");
        }
    }

    view.light = view.display.light[0].get();
    if (adds) {
        view.additive = view.display.added[0].get();
    }

    runPostEffects(view, PostEffect3D::Stage::Display);
    if (!view.runsOutput) {
        return;
    }

    preparePresentShader();
    const bool encodes = view.camera.outputColorSpace != graphics::Texture::ColorSpace::Linear;
    PresentBlock present{.settings = {0.0F, 0.0F, encodes ? 1.0F : 0.0F, 0.0F}, .area = block.area, .display = block.display};
    gpu::Device::Bindings colors;
    colors.textures[0] = view.light;
    colors.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    if (adds) {
        colors.textures[1] = view.additive;
        colors.samplers[1] = colors.samplers[0];
    }

    constexpr std::array<std::string_view, 1> kAdditive{"additive"};
    const std::span<const std::string_view> features = adds ? std::span<const std::string_view>(kAdditive) : std::span<const std::string_view>();
    const gpu::Device::Image other = view.light == view.display.light[0].get() ? view.display.light[1].get() : view.display.light[0].get();
    const gpu::Device::Pipeline encoding = ScreenPass3D::getPipeline(device, *presentShader, adds ? 1 : 0, "present3d", features, deviceSupport.getColorFormat(), gpu::Device::ColorMask::All, passViews);
    const gpu::Device::ColorAttachment encoded{.image = other, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(device, composer, encoded, view.areaWidth, view.areaHeight, encoding, colors, std::as_bytes(std::span(&present, 1)), "haylen-encode3d-pass", passViews);
    view.light = other;
    if (adds) {
        present.settings[3] = 1.0F;
        colors.textures[0] = view.additive;
        const gpu::Device::Image otherAdded = view.additive == view.display.added[0].get() ? view.display.added[1].get() : view.display.added[0].get();
        const gpu::Device::Pipeline plain = ScreenPass3D::getPipeline(device, *presentShader, 0, "present3d", {}, deviceSupport.getColorFormat(), gpu::Device::ColorMask::All, passViews);
        const gpu::Device::ColorAttachment encodedAdded{.image = otherAdded, .load = gpu::Device::Load::DontCare};
        ScreenPass3D::draw(device, composer, encodedAdded, view.areaWidth, view.areaHeight, plain, colors, std::as_bytes(std::span(&present, 1)), "haylen-encode3d-added-pass", passViews);
        view.additive = otherAdded;
    }

    runPostEffects(view, PostEffect3D::Stage::Output);
}

// The present shader takes its package the first time a view runs effects of the display.
void Renderer3D::State::preparePresentShader() {
    if (presentShader) {
        return;
    }

    presentShader = shaders.get("present3d");
    presentShader->prepare(device);
}

// The nine harmonics of the ambient light of the environment along the up axis, as `haylen_environment_irradiance` of the shader library adds them.
math::Vec3 Renderer3D::State::getSkyIlluminance(const View& view) noexcept {
    math::Vec3 light{};
    for (const auto& [harmonic, share] : {std::pair{0U, 0.282095F}, std::pair{1U, 0.488603F}, std::pair{6U, -0.315392F}, std::pair{8U, -0.546274F}}) {
        const std::array<float, 4>& color = view.lights.irradiance[harmonic];
        light += math::Vec3{color[0], color[1], color[2]} * share;
    }

    return {std::max(light.x, 0.0F), std::max(light.y, 0.0F), std::max(light.z, 0.0F)};
}

// The grids of light probes light the surfaces on the GPU alone, so an effect that needs their light at the camera reads it from a pixel. The point lies on the near plane, in the clusters of the lights as the surfaces do.
void Renderer3D::State::drawEyeLight(View& view) {
    view.litByProbes = view.postNeeds.probeLight && !view.lightProbeGrids.empty() && EnvironmentBaker3D::canBake(device.getGpu().getCapabilities());
    if (!view.litByProbes) {
        return;
    }

    constexpr gpu::Device::PixelFormat kFormat = gpu::Device::PixelFormat::Rgba16Float;
    if (!view.eyeLight.isValid()) {
        view.eyeLight = device.createRenderTarget(1, 1, {.filter = graphics::Texture::Filter::Nearest, .colorSpace = graphics::Texture::ColorSpace::Linear}, {.colors = {kFormat}, .announcesLoss = false});
    }

    if (!eyeLightShader) {
        eyeLightShader = shaders.get("eyelight3d");
    }

    const float nearDepth = math::Mat4::getDepthEnds(depth.depthRange, depth.reversedDepth).first;
    const math::Mat4 toWorld = view.grouped ? view.planningViewProjection.getInverse() : view.inverseViewProjection;
    const math::Vec4 middle = toWorld * math::Vec4{0.0F, 0.0F, nearDepth, 1.0F};
    const std::array<float, 4> lens{middle.x / middle.w, middle.y / middle.w, middle.z / middle.w, 0.0F};

    gpu::Device::Bindings bindings;
    bindings.uniformBuffers[kLightsBlock] = {.buffer = view.lightsBuffer.getGpuBuffer()};
    if (deviceSupport.getTier() == Tier3D::Modern) {
        bindings.storageBuffers[kLightRecordsStorage] = view.lightRecordsBuffer.getGpuBuffer();
        bindings.storageBuffers[kClusterWordsStorage] = view.clusterBuffer.getGpuBuffer();
    } else {
        bindings.textures[kLightDataSlot] = view.lightImage.get();
        bindings.samplers[kLightSamplerSlot] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    }

    bindings.textures[kLightLayersSlot] = lightLayers.getImage();
    bindings.samplers[kLinearSamplerSlot] = linearSampler;
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(device, *eyeLightShader, 0, "eyelight3d", kFormat, gpu::Device::ColorMask::All);
    const gpu::Device::ColorAttachment color{.image = view.eyeLight.getColorAttachment(0), .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(device, composer, color, 1, 1, pipeline, bindings, std::as_bytes(std::span(lens)), "haylen-eyelight3d-pass");
    ++stats.passes;
    ++stats.drawCalls;
}

// Each effect of the stage runs on the light that the one before returned and writes into the image of the two that does not hold it, and the next step of the view reads the light of the last. The effects of the scene place points through the projection with the jitter of the frame, which their light holds, and those of the lens through the projection without it.
void Renderer3D::State::runPostEffects(View& view, PostEffect3D::Stage stage) {
    const bool scene = stage == PostEffect3D::Stage::Scene;
    const bool shown = stage == PostEffect3D::Stage::Display || stage == PostEffect3D::Stage::Output;
    const StepImages& images = getStageImages(view, stage);
    const bool resized = images.shape.width != view.width || images.shape.height != view.height;
    const bool holds = scene ? view.history : shown ? view.continues : view.lightHolds;
    std::array<ViewEffect3D::Eye, gpu::Device::kMultiviewViews> storage{};
    const std::span<const ViewEffect3D::Eye> eyes = makeEyes(view, !scene, storage);
    for (std::size_t index = 0; index < view.postEffects.size(); ++index) {
        if (view.postEffects[index]->getStage() != stage) {
            continue;
        }

        const gpu::Device::Image output = images.light[0].get() == view.light ? images.light[1].get() : images.light[0].get();
        const gpu::Device::Image additiveOutput = !view.keepsAdded ? gpu::Device::Image{} : images.added[0].get() == view.additive ? images.added[1].get() : images.added[0].get();
        const PostEffect3D::Frame input{
            .device = device,
            .composer = composer,
            .shaders = shaders,
            .camera = view.camera,
            .name = view.postEntries[index]->name,
            .settings = view.postEntries[index]->settings,
            .tier = deviceSupport.getTier(),
            .view = static_cast<std::size_t>(&view - views.data()),
            .frame = getEffectFrame(view),
            .width = images.shape.width,
            .height = images.shape.height,
            .pixelsPerPoint = resized ? pixelsPerPoint : getViewPixelsPerPoint(view),
            .format = images.shape.format,
            .compresses = !shown && view.compresses,
            .exposure = shown ? 1.0F : view.exposure,
            .light = view.light,
            .output = output,
            .additive = view.additive,
            .additiveOutput = additiveOutput,
            .eyes = eyes,
            .lights = getLights(view),
            .skyIlluminance = getSkyIlluminance(view),
            .probeLight = view.litByProbes ? view.eyeLight.getTexture() : graphics::Texture{},
            .depth = drawsGBuffer(view) ? view.surfaceDepths[view.depthIndex].get() : gpu::Device::Image{},
            .farDepth = depth.reversedDepth ? 0.0F : 1.0F,
            .normals = view.surfaceNormals.get(),
            .motion = view.motion.get(),
            .history = holds,
            .stillFrames = view.stillFrames,
            .seconds = frameSeconds,
            .tile = resized ? view.areaTile : view.tile,
            .reducedMotion = reducedMotion,
            .parameters = parameters,
        };
        composer.pushDebugGroup(view.postEntries[index]->name);
        const PostEffect3D::Result result = view.postEffects[index]->render(input);
        composer.popDebugGroup();
        if (view.keepsAdded && !result.additive.isValid()) {
            throw std::invalid_argument(std::format("The effect of the lens of 3D views \"{}\" returned no image of the light that a view whose camera clears only its depth adds to what lies behind it. Return that image with the light of the effect.", view.postEntries[index]->name));
        }

        const bool masked = view.postMaskOfEffect[index] != kNoMask;
        view.light = masked ? mixPostMask(view, index, images.light, input.light, result.light) : result.light;
        view.additive = masked && view.keepsAdded ? mixPostMask(view, index, images.added, input.additive, result.additive) : result.additive;
        view.settling = view.settling || result.settling;
        ++stats.effects;
    }
}

// The filters that take the light of a view to the size of its area: the filter of its upscaling, or the average of the pixels that each pixel of the area spans for a view larger than its area, and then the sharpening of a camera whose upscaling asks for it. The light that an antialiasing took to the size of the area only sharpens. A view larger than its area averages its detail down, so it never sharpens.
Renderer3D::State::Scaling Renderer3D::State::planScaling(const View& view) {
    Scaling scaling;
    const bool larger = view.width > view.areaWidth || view.height > view.areaHeight;
    if (larger) {
        scaling.filters[scaling.count++] = ScaleFilter::Average;
        return scaling;
    }

    const Camera3D::Upscaling upscaling = view.camera.upscaling;
    if (view.lightWidth != view.areaWidth || view.lightHeight != view.areaHeight) {
        scaling.filters[scaling.count++] = upscaling == Camera3D::Upscaling::Nearest ? ScaleFilter::Nearest : upscaling == Camera3D::Upscaling::Sharp ? ScaleFilter::Edges : ScaleFilter::Average;
    }

    const bool gathers = upscaling == Camera3D::Upscaling::Temporal && view.antialiasingNeeds.upscales;
    if ((upscaling == Camera3D::Upscaling::Sharp || gathers) && view.camera.sharpness > 0.0F) {
        scaling.filters[scaling.count++] = ScaleFilter::Sharpen;
    }

    return scaling;
}

// A view whose light has another size than its area filters it into an image of the size of its area, and one whose camera sharpens it brings the contrast of its detail back there.
void Renderer3D::State::rescale(View& view) {
    const Scaling scaling = planScaling(view);
    keepStepImages(view, view.scaled, {.count = scaling.count, .adds = view.keepsAdded, .width = view.areaWidth, .height = view.areaHeight, .format = view.format}, "haylen-scale3d", "haylen-scale3d-added");
    if (scaling.count == 0) {
        return;
    }

    prepareScaleShader();
    int width = view.lightWidth;
    int height = view.lightHeight;
    for (std::size_t index = 0; index < scaling.count; ++index) {
        const float across = static_cast<float>(width) / static_cast<float>(view.areaWidth);
        const float down = static_cast<float>(height) / static_cast<float>(view.areaHeight);
        const float lookups = std::max(std::ceil(std::max(across, down) - 1e-3F), 1.0F);
        const ScaleBlock block{.settings = {across, down, lookups, view.camera.sharpness}, .size = {1.0F / static_cast<float>(width), 1.0F / static_cast<float>(height), view.compresses ? 1.0F : 0.0F, 0.0F}};
        view.light = drawScale(view, scaling.filters[index], view.light, view.scaled.light[index].get(), block, "haylen-scale3d-pass");
        if (view.keepsAdded) {
            view.additive = drawScale(view, scaling.filters[index], view.additive, view.scaled.added[index].get(), block, "haylen-scale3d-added-pass");
        }

        width = view.areaWidth;
        height = view.areaHeight;
    }
}

// Draws a filter of the scale of a view over the image of the size of its area, which it returns.
gpu::Device::Image Renderer3D::State::drawScale(const View& view, ScaleFilter filter, gpu::Device::Image source, gpu::Device::Image target, const ScaleBlock& block, std::string_view label) {
    gpu::Device::Bindings bindings;
    bindings.textures[0] = source;
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const int passViews = getViews(view);
    const auto index = static_cast<std::size_t>(filter);
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(device, *scaleShader, index, kScalePrograms[index], {}, view.format, gpu::Device::ColorMask::All, passViews);
    const gpu::Device::ColorAttachment color{.image = target, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(device, composer, color, view.areaWidth, view.areaHeight, pipeline, bindings, std::as_bytes(std::span(&block, 1)), label, passViews);
    return target;
}

// The reactive mask and the image of the colors of a view keep the size of the view and of its area while its antialiasing reads them, and leave with it.
void Renderer3D::State::prepareFrameData(View& view) {
    const bool reactive = view.antialiasing && view.antialiasingNeeds.reactive;
    if (!reactive) {
        view.reactive = {};
    } else if (!view.reactive.isValid() || view.reactiveWidth != view.width || view.reactiveHeight != view.height) {
        view.reactiveWidth = view.width;
        view.reactiveHeight = view.height;
        view.reactive = makeStepImage(view, view.width, view.height, kRevealageFormat, "haylen-reactive3d");
    }

    const bool colors = view.antialiasing && view.antialiasingNeeds.color;
    if (!colors) {
        view.colors = {};
    } else if (!view.colors.isValid() || view.colorsWidth != view.areaWidth || view.colorsHeight != view.areaHeight) {
        view.colorsWidth = view.areaWidth;
        view.colorsHeight = view.areaHeight;
        view.colors = makeStepImage(view, view.areaWidth, view.areaHeight, deviceSupport.getColorFormat(), "haylen-colors3d");
    }
}

// The automatic exposure that the output of a view applied in the frame before, which the view measures again only once its antialiasing ran, or the exposure that the tiles of a capture hold, and none before a frame measured it.
gpu::Device::Image Renderer3D::State::getAutoExposure(const View& view) const {
    if (!view.adapts) {
        return {};
    }

    const View& measured = view.eyeLayer == 1 ? views[*view.partner] : view;
    if (measured.lockedExposure.isValid()) {
        return measured.lockedExposure.getTexture().getResource()->getImage();
    }

    const graphics::RenderTarget& adapted = measured.adapted[measured.adaptedIndex];
    return adapted.isValid() ? adapted.getTexture().getResource()->getImage() : gpu::Device::Image{};
}

// The image that the antialiasing of a view may write keeps while the light that it returns holds its size and format, and leaves with the antialiasing. The history of the antialiasing goes on while the same one ran in the frame before for the same image, so a view that only changes the size it draws at while its antialiasing upscales it keeps what it gathered.
void Renderer3D::State::prepareAntialiasing(View& view) {
    const bool kept = keepStepImages(view, view.antialiased, {.count = view.antialiasing ? 1U : 0U, .adds = view.keepsAdded, .width = view.lightWidth, .height = view.lightHeight, .format = view.format}, "haylen-antialiased3d", "haylen-antialiased3d-added");
    view.smooths = view.antialiasing != nullptr && view.continues && kept && view.smoothedBy.lock() == view.antialiasing;
    view.smoothedBy = view.antialiasing;
}

// The antialiasing of the view smooths the light that its samples resolved into, and the later steps of the view read the light it returns. It takes the frames of a still view as still only once the effects of the view keep their results, so it never gathers the noise of an effect that still gathers its own.
void Renderer3D::State::antialias(View& view) {
    view.settledFrames = view.stillFrames > 0 && !view.settling ? view.settledFrames + 1 : 0;
    view.resolved = false;
    if (!view.antialiasing) {
        return;
    }

    const bool moving = view.motion.isValid();
    std::array<ViewEffect3D::Eye, gpu::Device::kMultiviewViews> storage{};
    const Antialiasing3D::Frame input{
        .device = device,
        .composer = composer,
        .shaders = shaders,
        .camera = view.camera,
        .tier = deviceSupport.getTier(),
        .view = static_cast<std::size_t>(&view - views.data()),
        .frame = getEffectFrame(view),
        .eyes = makeEyes(view, false, storage),
        .width = view.width,
        .height = view.height,
        .outputWidth = view.lightWidth,
        .outputHeight = view.lightHeight,
        .format = view.format,
        .compresses = view.compresses,
        .light = view.light,
        .output = view.antialiased.light[0].get(),
        .additive = view.additive,
        .additiveOutput = view.antialiased.added[0].get(),
        .depth = moving ? view.surfaceDepths[view.depthIndex].get() : gpu::Device::Image{},
        .farDepth = depth.reversedDepth ? 0.0F : 1.0F,
        .motion = view.motion.get(),
        .jitter = view.jitter,
        .previousJitter = view.previousJitter,
        .history = view.smooths,
        .stillFrames = view.settledFrames,
        .exposure = view.exposure,
        .pixelsPerPoint = getViewPixelsPerPoint(view),
        .autoExposure = getAutoExposure(view),
        .reactive = view.reactive.get(),
        .color = view.colors.get(),
        .tile = view.tile,
        .parameters = parameters,
    };
    const Antialiasing3D::Result result = view.antialiasing->render(input);
    if (view.keepsAdded && !result.additive.isValid()) {
        throw std::invalid_argument(std::format("The antialiasing of 3D views \"{}\" returned no image of the light that a view whose camera clears only its depth adds to what lies behind it. Return that image with the light it smooths.", view.camera.antialiasing));
    }

    view.light = result.light;
    view.additive = result.additive;
    view.resolved = view.settledFrames > 0 && !result.settling;
    view.settling = view.settling || result.settling;
}

// A view takes the passes whose connections are not blocked, in the order of their names, and keeps their materials for its frame.
void Renderer3D::State::takePasses(View& view) const {
    view.passes.clear();
    for (const auto& [name, entry] : passes) {
        if (entry->isConnected() && !entry->isBlocked()) {
            view.passes.push_back({.material = entry->value.material, .layers = entry->value.layers, .tags = entry->value.tags, .overlay = entry->value.point == PassOptions::Point::Overlay});
        }
    }
}

// The ranges of the draws of a whole instance: one for its copies that draw mirrored and one for the others, each where it has some.
void Renderer3D::State::takeWhole(std::vector<CopyRange>& ranges, const RenderWorld3D::Instances& instances, std::uint32_t place) {
    ranges.clear();
    for (const bool mirrored : {false, true}) {
        if (instances.getCopyCount(place, mirrored) != 0) {
            ranges.push_back({.mirrored = mirrored});
        }
    }
}

// Adds the ranges of the blocks of a batch that the stream names in their order, one for each stretch of records that follow one another. The modern tier lists the places of records that lie apart in the stream, 4 bytes for each copy, and draws them all at once. The portable tier reads whole records from its stream, so it draws the longest stretches from the buffer of the batch and lists only the copies of the short ones.
void Renderer3D::State::takeBlocks(Stream& stream, const RenderWorld3D::Instances& instances, std::uint32_t place, std::vector<CopyRange>& ranges) const {
    constexpr std::size_t kPortableRanges = 16;
    const CopyBlocks3D& copies = instances.batches[place].blocks;
    const std::size_t most = deviceSupport.getTier() == Tier3D::Modern ? 1 : kPortableRanges;
    for (const bool flips : {false, true}) {
        const std::size_t first = ranges.size();
        for (const std::uint32_t index : stream.chosenBlocks) {
            const CopyBlocks3D::Block& block = copies.getBlocks()[index];
            if ((block.first >= copies.getStraightCount()) != flips) {
                continue;
            }

            const std::uint32_t record = instances.getFirstRecord(place, block);
            if (ranges.size() > first && ranges.back().first + ranges.back().count == record) {
                ranges.back().count += block.count;
            } else {
                ranges.push_back({.first = record, .count = block.count, .mirrored = flips != instances.isMirrored(place)});
            }
        }

        listShortRanges(stream, place, ranges, first, most);
    }
}

// Joins the shortest of the ranges from the first on into one that the stream lists, so at most the given count stays.
void Renderer3D::State::listShortRanges(Stream& stream, std::uint32_t place, std::vector<CopyRange>& ranges, std::size_t first, std::size_t most) {
    const std::span<CopyRange> taken = std::span(ranges).subspan(first);
    if (taken.size() <= most) {
        return;
    }

    std::ranges::sort(taken, [](const CopyRange& lhs, const CopyRange& rhs) { return lhs.count != rhs.count ? lhs.count > rhs.count : lhs.first < rhs.first; });
    const std::span<CopyRange> apart = taken.subspan(most - 1);
    std::ranges::sort(apart, {}, &CopyRange::first);
    CopyRange list{.first = static_cast<std::uint32_t>(stream.runPlaces.size()), .listed = true, .mirrored = apart.front().mirrored};
    for (const CopyRange& range : apart) {
        for (std::uint32_t record = range.first; record < range.first + range.count; ++record) {
            stream.runPlaces.push_back(record);
        }

        list.count += range.count;
    }

    stream.batchRuns.push_back({.place = place, .first = list.first, .count = list.count});
    ranges.resize(first + most - 1);
    ranges.push_back(list);
}

// Lists a draw of a view for each range of copies and gathers what its material asks of the view.
void Renderer3D::State::listDraw(View& view, const Draw& draw, const RenderWorld3D::Instances& instances, const Material3D& material, std::span<const CopyRange> ranges) const {
    const auto listed = static_cast<std::uint32_t>(ranges.size());
    for (const CopyRange& range : ranges) {
        view.draws.push_back(draw);
        view.draws.back().shells = static_cast<std::uint32_t>(material.getShells());
        view.draws.back().key |= range.mirrored ? ShadowPlanner3D::kMirroredKey : 0U;
        view.draws.back().range = range;
    }

    view.digest = fold(fold(fold(fold(fold(view.digest, draw.place), draw.submesh), draw.level), draw.pass), static_cast<std::uint8_t>(draw.fade) | (draw.clips != 0 ? 256U : 0U));
    view.digest = fold(view.digest, draw.clips != 0 ? instances.clips->getVersion(instances.clipGroups[draw.place]) : 0U);
    const Mesh3D& mesh = instances.meshes[draw.place];
    if (foldSurface(view.digest, mesh, material)) {
        askLevels(view, {.sphere = instances.bounds[draw.place], .scale = getLargestScale(instances, draw.place), .mesh = &mesh, .slot = mesh.getSubmeshes(draw.level)[draw.submesh].material}, material);
    }

    view.splatDraws += isCloud(instances, draw) ? listed : 0U;
    view.weightedDraws += isWeighted(view, instances, draw, material) ? listed : 0U;
    view.blendedDraws += getQueue(material) == Queue::Blend && !isUntoned(material) ? listed : 0U;
    view.untonedDraws += isUntoned(material) ? listed : 0U;
    view.stencilDraws += material.getOptions().stencil ? listed : 0U;
    view.transmissiveDraws += Material3D::isTransmissive(material.getOptions()) ? listed : 0U;
    view.readsTime = view.readsTime || readsTime(material);
    view.softDraws += isSoft(material) ? listed : 0U;
    if (const std::optional<lighting3d::Environment3D>& environment = material.getOptions().reflectionEnvironment) {
        takeReflectionEnvironment(view, *environment);
    }
}

// The contour of a surface draws in the queue of the surface, after or before the surfaces of its material, since its key takes the tangents without lights that no standard surface has, so the contours of a material and a mesh join their runs as the surfaces do. The digest of the view follows the surface, whose material holds the contour.
void Renderer3D::State::listContour(View& view, const Draw& draw, std::span<const CopyRange> ranges) {
    for (const CopyRange& range : ranges) {
        view.draws.push_back(draw);
        view.draws.back().key = (draw.key & ~(std::uint64_t{kLitBit} << kPipelineShift)) | (std::uint64_t{kTangentBit} << kPipelineShift) | (range.mirrored ? ShadowPlanner3D::kMirroredKey : 0U);
        view.draws.back().part = Part::Contour;
        view.draws.back().range = range;
    }
}

// The lines of a surface blend in its place of the order of the view, after it.
void Renderer3D::State::listWireframe(View& view, const Draw& draw, const RenderWorld3D::Instances& instances, const Material3D& material, Queue queue, float distance, std::span<const CopyRange> ranges) const {
    const Material3D& lines = material.getWireframe();
    const Mesh3D& mesh = instances.meshes[draw.place];
    Draw drawn = draw;
    drawn.key = makeKey(queue == Queue::Overlay ? queue : Queue::Blend, getPipelineBits(mesh, lines, false, false), mesh, lines, distance);
    drawn.part = Part::Wireframe;
    listDraw(view, drawn, instances, lines, ranges);
}

// The views cull in parallel, so the materials of the contours and the wireframes that they list take their changes after it, on the frame thread.
void Renderer3D::State::prepareLines(const View& view) const {
    const RenderWorld3D::Instances instances = view.world->getInstances();
    for (const Draw& draw : view.draws) {
        if (draw.part == Part::Surface) {
            continue;
        }

        const Material3D& material = getPartedMaterial(view, instances, draw);
        if (draw.part == Part::Wireframe) {
            if (!wireShader) {
                throw std::invalid_argument(Features3D::describeMissing(Features3D::kWireframes));
            }

            if (!instances.meshes[draw.place].getBarycentrics().isValid()) {
                throw std::invalid_argument("The wireframe of a material finds the edges of the triangles by the barycentric coordinates of the mesh it draws, which the mesh lacks. Give them to the data of the mesh with \"meshTools.addBarycentrics\", load its model with the option \"barycentrics\", or set the wireframe width of the material to 0.");
            }

            material.prepareWireframe(*wireShader);
            continue;
        }

        if (!contourShader) {
            throw std::invalid_argument(Features3D::describeMissing(Features3D::kContours));
        }

        const Mesh3D& mesh = instances.meshes[draw.place];
        if (!mesh.has(MeshData3D::Semantic::Normal) && !mesh.getContourNormals().isValid()) {
            throw std::invalid_argument("The contour of a material moves the vertices of the mesh it draws out along their normals, which the mesh lacks. Give the mesh normals, or set the contour width of the material to 0.");
        }

        material.prepareContour(*contourShader);
    }
}

// A view lists each environment that its draws reflect once a frame, and folds its number and version into its digest, so a change of the environment keeps the view from holding still.
void Renderer3D::State::takeReflectionEnvironment(View& view, const lighting3d::Environment3D& environment) {
    auto found = std::ranges::find(view.reflectionEnvironments, environment, &ReflectionEnvironment::environment);
    if (found == view.reflectionEnvironments.end()) {
        view.reflectionEnvironments.push_back({.environment = environment});
        found = std::prev(view.reflectionEnvironments.end());
    }

    if (found->listed) {
        return;
    }

    found->listed = true;
    view.digest = fold(fold(view.digest, environment.getId()), environment.getVersion());
}

// A view of a group camera reflects what the draws of its leader reflect. The environments that no draw of the frame lists leave the view, and the others take their bakes of the frame, which a device that bakes no environments leaves empty, so their draws reflect the environment of the view.
void Renderer3D::State::prepareReflectionEnvironments(View& view) {
    const View& leader = views[view.leader];
    if (&leader != &view) {
        for (ReflectionEnvironment& reflection : view.reflectionEnvironments) {
            reflection.listed = false;
        }

        for (const ReflectionEnvironment& reflection : leader.reflectionEnvironments) {
            if (reflection.listed) {
                takeReflectionEnvironment(view, reflection.environment);
            }
        }
    }

    std::erase_if(view.reflectionEnvironments, [](const ReflectionEnvironment& reflection) { return !reflection.listed; });
    for (ReflectionEnvironment& reflection : view.reflectionEnvironments) {
        reflection.bake = environments.request(reflection.environment, SkySight3D::find(*view.world, reflection.environment.getOptions(), getSkyEye(view)), frame);
        view.digest = fold(view.digest, reflection.bake ? reflection.bake->revision : 0U);
    }
}

// Each environment that a view reflects takes the lights block of the view with the reflection intensity, the mip levels and the turn of its own sky, which no reflection probe covers, while the ambient light stays that of the view, and the block goes with the upload when it changed. Returns whether every block stayed as it was.
bool Renderer3D::State::writeReflectionEnvironments(View& view) {
    bool kept = true;
    for (ReflectionEnvironment& reflection : view.reflectionEnvironments) {
        if (!reflection.bake) {
            continue;
        }

        reflection.lights = view.lights;
        reflection.lights.environment[0] = reflection.bake->reflectionIntensity;
        reflection.lights.environment[1] = static_cast<float>(reflection.bake->levels - 1);
        reflection.lights.environment[3] = 0.0F;
        const lighting3d::Environment3D::Options& options = reflection.environment.getOptions();
        reflection.lights.environmentTurn = getSkyTurn(options.sky == lighting3d::Environment3D::Sky::Atmosphere ? math::Quat::identity() : options.rotation);
        if (reflection.written == reflection.lights) {
            continue;
        }

        if (!reflection.buffer.isValid()) {
            reflection.buffer = device.createBuffer(sizeof(LightsBlock), {.usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-lights3d-reflection", .announcesLoss = false});
        }

        device.writeBuffer(reflection.buffer, 0, std::as_bytes(std::span(&reflection.lights, 1)));
        reflection.written = reflection.lights;
        stats.uploadedBytes += sizeof(LightsBlock);
        kept = false;
    }

    return kept;
}

// The environment that a material reflects in place of the environment of the view, once its bake of the frame is there.
const Renderer3D::State::ReflectionEnvironment* Renderer3D::State::findReflectionEnvironment(const View& view, const Material3D& material) noexcept {
    const std::optional<lighting3d::Environment3D>& environment = material.getOptions().reflectionEnvironment;
    if (!environment) {
        return nullptr;
    }

    const auto found = std::ranges::find(view.reflectionEnvironments, *environment, &ReflectionEnvironment::environment);
    return found != view.reflectionEnvironments.end() && found->bake ? &*found : nullptr;
}

// The sphere around everything that an instance draws in a view: its bounds, and past them the widest line of the contours of its materials and of the passes that draw it, so a line stays until it left the view too. The shader widens a line in meters by the mean of the axes of the matrix of each copy, which the longest one bounds, and a line in points by the distance of each vertex along the camera, which the far side of the bounds bounds.
math::Sphere3D Renderer3D::State::getDrawnBounds(const View& view, const RenderWorld3D::Instances& instances, std::uint32_t place, const math::Mat4& viewProjection) const noexcept {
    math::Sphere3D drawn = instances.bounds[place];
    RenderWorld3D::ContourReach reach = instances.contours[place];
    for (const ViewPass& pass : view.passes) {
        if (!pass.overlay && (pass.layers & instances.layers[place]) != 0) {
            reach = reach.join(pass.material);
        }
    }

    if (reach.meters > 0.0F) {
        const math::Vec3 scale = instances.scales[place];
        const RenderWorld3D::Batch& batch = instances.batches[place];
        drawn.radius += reach.meters * std::max({std::abs(scale.x), scale.y, scale.z}) * (batch.batched ? batch.scale : 1.0F);
    }

    if (reach.points > 0.0F) {
        const math::Vec4 wRow = viewProjection.getRow(3);
        const float distance = math::Vec4::dot(wRow, math::Vec4::fromVec3(drawn.center, 1.0F)) + wRow.getXyz().getLength() * drawn.radius;
        const float height = viewProjection.getRow(1).getXyz().getLength() * static_cast<float>(view.height);
        drawn.radius += reach.points * 2.0F * std::max(distance, 0.0F) * getViewPixelsPerPoint(view) / std::max(height, 1e-6F);
    }

    return drawn;
}

// Skips the hidden and shadow only instances and those outside the frustum of the camera, then lists a draw for every submesh of the others and of the passes that draw them, and sorts them.
void Renderer3D::State::cull(View& view) const {
    chooseDecals(view);
    chooseProbes(view);
    chooseFogVolumes(view);
    chooseLights(view);
    const bool shadowed = view.shadows.hasTiles();
    const RenderWorld3D::Instances instances = view.world->getInstances();
    view.draws.clear();
    view.caps.clear();
    view.capDraws.clear();
    view.stream.clear();
    view.hiddenLevels.clear();
    view.shownLevels.clear();
    view.shownBatches.clear();
    view.instances = 0;
    for (ReflectionEnvironment& reflection : view.reflectionEnvironments) {
        reflection.listed = false;
    }

    view.culled = 0;
    view.distanceCulled = 0;
    view.occlusionCulled = 0;
    view.lodDraws = 0;
    beginLevels(view);
    takePasses(view);
    view.weightedDraws = 0;
    view.blendedDraws = 0;
    view.untonedDraws = 0;
    view.stencilDraws = 0;
    view.transmissiveDraws = 0;
    view.softDraws = 0;
    view.splatDraws = 0;
    view.readsTime = std::ranges::any_of(view.fogVolumes, [&view](const BoxCandidate& candidate) { return view.world->getFogVolumes()[candidate.place].volume.isMoving(); });
    view.previousDigest = view.digest;
    view.digest = fold(fold(0, view.world->getLightsVersion()), qualityVersion);
    const ShadowPlanner3D::Shares shares = getShadowShares(view);
    view.digest = fold(fold(view.digest, std::bit_cast<std::uint32_t>(shares.sun)), std::bit_cast<std::uint32_t>(shares.local));
    view.digest = fold(view.digest, std::bit_cast<std::uint32_t>(getViewPixelsPerPoint(view)));
    foldCamera(view);
    if (const std::optional<RenderWorld3D::Caustics>& caustics = view.world->getCaustics()) {
        foldTexture(view.digest, caustics->picture);
        for (const float value : {caustics->scale, caustics->area, caustics->offset.x, caustics->offset.y, caustics->level, caustics->start, caustics->focus}) {
            view.digest = fold(view.digest, std::bit_cast<std::uint32_t>(value));
        }
    }

    for (const CloudLayers3D::Shadow& shadow : view.cloudShadows) {
        if (shadow.strength > 0.0F) {
            foldTexture(view.digest, shadow.picture);
            for (const float value : {shadow.area, shadow.level, shadow.offset.x, shadow.offset.y, shadow.strength}) {
                view.digest = fold(view.digest, std::bit_cast<std::uint32_t>(value));
            }
        }
    }

    for (const DecalCandidate& candidate : view.decals) {
        const RenderWorld3D::DecalOptions& decal = view.world->getDecals()[candidate.place].options;
        for (const graphics::Texture* texture : {&decal.baseColorTexture, &decal.normalTexture, &decal.ormTexture, &decal.emissiveTexture}) {
            foldTexture(view.digest, *texture);
        }
    }

    for (std::size_t index = 0; index < view.lightCandidates.size() - view.lightsCut; ++index) {
        foldTexture(view.digest, getLights(view)[view.lightCandidates[index].place].cookie);
    }

    if (view.prepares) {
        view.verdicts.clear();
        listPrepared(view, instances, shadowed);
    } else {
        showGroups(view, instances, shadowed);
        classify(view, instances);
    }

    for (std::uint32_t place = 0; place < view.verdicts.size(); ++place) {
        const Verdict verdict = view.verdicts[place];
        if (verdict != Verdict::Visible) {
            view.culled += verdict == Verdict::Outside ? 1U : 0U;
            view.distanceCulled += verdict == Verdict::Distant ? 1U : 0U;
            view.occlusionCulled += verdict == Verdict::Occluded ? 1U : 0U;
            continue;
        }

        const Mesh3D& mesh = instances.meshes[place];
        const LodGroups3D::Member* member = instances.getMember(place);
        const int groupStep = member != nullptr ? getMemberStep(view, member->group, member->level).value_or(0) : 0;
        if (instances.drawsBlocks(place)) {
            showBlocks(view, instances, place, shadowed, groupStep);
            continue;
        }

        LodLevels3D::Shown shown;
        if (!mesh.getLods().empty()) {
            shown = showLevel(view, instances, place, shadowed, groupStep != 0);
        }

        // An instance fades with its group unless some material of it has no program that leaves points out, which then comes and leaves at once.
        if (groupStep != 0) {
            const bool fades = askLevel(view, instances, place, shown.level, shadowed) == LodPrograms3D::Readiness::Ready;
            if (groupStep < 0) {
                if (fades) {
                    listInstance(view, instances, place, shown.level, shadowed, Listing::Leaving, -groupStep);
                }

                continue;
            }

            shown = {.level = shown.level, .leaving = shown.level, .step = fades ? groupStep : 0};
        }

        if (shown.leaving != shown.level && shown.step > 0) {
            listInstance(view, instances, place, shown.leaving, shadowed, Listing::Leaving, shown.step);
        }

        if (mesh.getSubmeshes(shown.level).empty()) {
            view.hiddenLevels.push_back({.place = place, .level = shown.level});
            continue;
        }

        if (listInstance(view, instances, place, shown.level, shadowed, Listing::Shown, shown.step)) {
            ++view.instances;
            view.lodDraws += shown.level > 0 ? 1U : 0U;
        }
    }

    // A batch that left the view shows its blocks at their levels at once when it comes back.
    std::erase_if(view.blockLevels, [this](const auto& entry) { return entry.second.frame != frame; });
    sortDraws(view.draws);
    joinRuns(view.draws, view.stream, instances, false, view.receiverLayers, view.cells != nullptr);
    for (std::size_t tile = 0; tile < view.casters.size(); ++tile) {
        std::vector<Draw>& casters = view.casters[tile];
        casters.clear();
        if (tile >= view.shadows.cascadeCount) {
            continue;
        }

        gatherCasters(view, tile, view.shadows.cascades[tile].casters, casters);
        joinRuns(casters, view.stream, instances, true);
        std::vector<Draw>& transparent = view.transparentCasters[tile];
        transparent.clear();
        gatherCasters(view, tile, view.shadows.cascades[tile].transparent, transparent);
        joinRuns(transparent, view.stream, instances, true);
    }

    askCulling(view, instances);
}

// A view keeps its levels while it draws one world from frame to frame. Its levels change at once in the first frame of a view, after a cut of its camera, in a capture, for a camera without a duration, and in an app that leaves out the alpha mask, whose programs leave points out.
void Renderer3D::State::beginLevels(View& view) const {
    if (view.levelsWorld.lock() != view.world) {
        view.levels.reset();
        view.groupLevels.reset();
        view.blockLevels.clear();
        view.levelsWorld = view.world;
    }

    const float duration = getSightCamera(view).lodFadeDuration;
    const bool fades = duration > 0.0F && shaders.getFeatures().has(Features3D::kAlphaMask);
    view.askedDraws.clear();
    view.lodPrograms.begin();
    const LodLevels3D::Frame next{.number = frame, .continues = view.continues && view.capture == 0 && fades, .seconds = frameSeconds, .duration = duration};
    view.levels.begin(next);
    view.groupLevels.begin(next);
    view.levelsFrame = next;
}

// Whether the view needs its next frame for a level of detail that changes or waits for its programs.
bool Renderer3D::State::changesLevels(const View& view) noexcept {
    return view.levels.isChanging() || view.groupLevels.isChanging() || std::ranges::any_of(view.blockLevels, [](const auto& entry) { return entry.second.levels.isChanging(); });
}

// The level that a view shows an instance at. An instance whose group fades keeps its level, since its surfaces fade with the group, and any other keeps its level until the programs of the change are ready, since a view that waits for a program shows nothing. A mesh that streams its levels hears which one it needs and shows the finest that it holds until then.
LodLevels3D::Shown Renderer3D::State::showLevel(View& view, const RenderWorld3D::Instances& instances, std::uint32_t place, bool shadowed, bool holds) const {
    const LodLevels3D::Instance instance = getLevelsInstance(instances, place);
    const Mesh3D& mesh = instances.meshes[place];
    const std::uint32_t picked = pickLevel(view, instances, place);
    mesh.requestLevel(picked);
    const LodLevels3D::Shown shown = view.levels.choose(instance, std::max(picked, mesh.getLoadedLevel()), instances.teleported[place] != 0);
    if (shown.wanted == shown.level || holds) {
        return shown;
    }

    const LodPrograms3D::Readiness leaving = askLevel(view, instances, place, shown.level, shadowed);
    const LodPrograms3D::Readiness readiness = LodPrograms3D::join(leaving, askLevel(view, instances, place, shown.wanted, shadowed));
    return readiness == LodPrograms3D::Readiness::Unknown ? shown : view.levels.change(instance, shown.wanted, readiness == LodPrograms3D::Readiness::Ready);
}

// A view shows a batch by its blocks: it leaves out the blocks outside its frustum and picks a level for every other one, or keeps the level of each while the group of the instance fades. The change of a block takes `kBlockSteps` steps, so the blocks that change together share their draws and a batch takes a bounded count of them, whatever its count of blocks. The mesh hears the finest level that a block in sight needs.
void Renderer3D::State::showBlocks(View& view, const RenderWorld3D::Instances& instances, std::uint32_t place, bool shadowed, int groupStep) const {
    constexpr int kBlockSteps = 4;
    constexpr int kStep = LodLevels3D::kSteps / kBlockSteps;
    const Mesh3D& mesh = instances.meshes[place];
    const bool leveled = !mesh.getLods().empty();
    const std::span<const CopyBlocks3D::Block> blocks = instances.batches[place].blocks.getBlocks();
    const math::Mat4& viewProjection = view.grouped ? view.planningViewProjection : view.viewProjection;
    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(viewProjection, depth.depthRange);
    const float margin = getDrawnBounds(view, instances, place, viewProjection).radius - instances.bounds[place].radius;
    if (leveled) {
        BlockLevels& kept = view.blockLevels[instances.slots[place]];
        kept.frame = frame;
        kept.levels.begin(view.levelsFrame);
        view.shownBatches.push_back({.place = place, .first = static_cast<std::uint32_t>(view.shownLevels.size()), .count = static_cast<std::uint32_t>(blocks.size())});
    }

    view.seenBlocks.clear();
    std::uint32_t finest = std::numeric_limits<std::uint32_t>::max();
    for (std::uint32_t index = 0; index < blocks.size(); ++index) {
        math::Sphere3D bounds = RenderWorld3D::placeBounds(blocks[index].bounds, instances.transforms[place]);
        bounds.radius += margin;
        const bool seen = instances.culled[place] == 0 || frustum.classify(bounds) != math::Frustum3D::Containment::Outside;
        LodLevels3D::Shown shown;
        if (leveled) {
            shown = showBlockLevel(view, instances, place, index, shadowed, groupStep != 0 || !seen);
            view.shownLevels.push_back(static_cast<std::uint8_t>(shown.level));
        }

        if (!seen) {
            continue;
        }

        finest = std::min(finest, shown.wanted);
        if (groupStep != 0) {
            view.seenBlocks.push_back({.block = index, .level = shown.level, .fade = groupStep});
            continue;
        }

        const bool changes = shown.step > 0 && shown.leaving != shown.level;
        const int step = changes ? std::clamp((shown.step + kStep / 2) / kStep, 1, kBlockSteps - 1) * kStep : 0;
        view.seenBlocks.push_back({.block = index, .level = shown.level, .fade = step});
        if (changes) {
            view.seenBlocks.push_back({.block = index, .level = shown.leaving, .fade = -step});
        }
    }

    if (view.seenBlocks.empty()) {
        return;
    }

    if (leveled) {
        mesh.requestLevel(finest);
    }

    listBlocks(view, instances, place, shadowed);
}

// The level of a block of copies, which follows the rules of an instance: it is measured by the largest copy of the block where the block comes closest to the eye, so no copy shows coarser than it would alone, and a change waits for its programs. A block that holds still for its group keeps its level, and one out of sight takes its level at once.
LodLevels3D::Shown Renderer3D::State::showBlockLevel(View& view, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t block, bool shadowed, bool holds) const {
    const Mesh3D& mesh = instances.meshes[place];
    const CopyBlocks3D& copies = instances.batches[place].blocks;
    const CopyBlocks3D::Block& entry = copies.getBlocks()[block];
    const math::Sphere3D whole = RenderWorld3D::placeBounds(entry.bounds, instances.transforms[place]);
    math::Sphere3D largest = RenderWorld3D::placeBounds({.center = entry.bounds.center, .radius = entry.radius}, instances.transforms[place]);
    const math::Vec3 toEye = getSightCamera(view).position - whole.center;
    const float distance = toEye.getLength();
    if (distance > 0.0F) {
        largest.center = largest.center + toEye * (std::clamp(whole.radius - largest.radius, 0.0F, distance) / distance);
    }

    LodLevels3D& levels = view.blockLevels.at(instances.slots[place]).levels;
    const LodLevels3D::Instance instance{.slot = block, .generation = copies.getGeneration(), .mesh = mesh.getId()};
    const float share = getShare(view, largest, getProjectionScale(view)) * instances.lodBiases[place];
    const std::uint32_t picked = LodLevels3D::pick(mesh.getLods(), share, levels.getLevel(instance, entry.level));
    const LodLevels3D::Shown shown = levels.choose(instance, std::max(picked, mesh.getLoadedLevel()), instances.teleported[place] != 0);
    if (shown.wanted == shown.level || holds) {
        return shown;
    }

    const LodPrograms3D::Readiness leaving = askLevel(view, instances, place, shown.level, shadowed);
    const LodPrograms3D::Readiness readiness = LodPrograms3D::join(leaving, askLevel(view, instances, place, shown.wanted, shadowed));
    return readiness == LodPrograms3D::Readiness::Unknown ? shown : levels.change(instance, shown.wanted, readiness == LodPrograms3D::Readiness::Ready);
}

// The blocks that a view shows at one level and one step of a change draw together, the levels that come before those that leave.
void Renderer3D::State::listBlocks(View& view, const RenderWorld3D::Instances& instances, std::uint32_t place, bool shadowed) const {
    const Mesh3D& mesh = instances.meshes[place];
    std::ranges::sort(view.seenBlocks, [](const SeenBlock& lhs, const SeenBlock& rhs) { return std::tuple(lhs.level, -lhs.fade, lhs.block) < std::tuple(rhs.level, -rhs.fade, rhs.block); });
    bool drawn = false;
    std::size_t index = 0;
    while (index < view.seenBlocks.size()) {
        const SeenBlock first = view.seenBlocks[index];
        view.stream.chosenBlocks.clear();
        while (index < view.seenBlocks.size() && view.seenBlocks[index].level == first.level && view.seenBlocks[index].fade == first.fade) {
            view.stream.chosenBlocks.push_back(view.seenBlocks[index].block);
            view.digest = fold(view.digest, view.seenBlocks[index].block);
            ++index;
        }

        if (mesh.getSubmeshes(first.level).empty()) {
            continue;
        }

        // A level whose programs leave no points out comes and leaves at once.
        const bool fades = first.fade != 0 && askLevel(view, instances, place, first.level, shadowed) == LodPrograms3D::Readiness::Ready;
        if (first.fade < 0 && !fades) {
            continue;
        }

        view.blockRanges.clear();
        takeBlocks(view.stream, instances, place, view.blockRanges);
        const bool shown = listInstance(view, instances, place, first.level, shadowed, first.fade < 0 ? Listing::Leaving : Listing::Shown, fades ? std::abs(first.fade) : 0, view.blockRanges);
        drawn = drawn || shown;
    }

    if (drawn) {
        ++view.instances;
        view.lodDraws += view.seenBlocks.front().level > 0 ? 1U : 0U;
    }
}

LodLevels3D::Instance Renderer3D::State::getLevelsInstance(const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept {
    const std::uint32_t slot = instances.slots[place];
    return {.slot = slot, .generation = instances.generations[slot], .mesh = instances.meshes[place].getId()};
}

std::uint32_t Renderer3D::State::pickLevel(const View& view, const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept {
    const float share = getShare(view, instances.bounds[place], getProjectionScale(view)) * instances.lodBiases[place];
    const std::uint32_t current = view.levels.getLevel(getLevelsInstance(instances, place), std::as_const(*view.world).getLodLevels()[place]);
    return LodLevels3D::pick(instances.meshes[place].getLods(), share, current);
}

std::uint32_t Renderer3D::State::pickGroupLevel(const View& view, std::uint32_t slot) noexcept {
    const LodGroups3D::Group& group = view.world->getLodGroups().getGroups()[slot];
    const float share = getShare(view, group.bounds, getProjectionScale(view)) * group.options.lodBias;
    const std::uint32_t current = view.groupLevels.getLevel({.slot = slot, .generation = group.generation}, group.level);
    return std::max(LodLevels3D::pick(group.options.screenSizes, share, current), group.options.minLodLevel);
}

// Chooses the level of every group, the groups around it first. A group inside one that fades or shows another level keeps the level it has, so no surface fades twice.
void Renderer3D::State::showGroups(View& view, const RenderWorld3D::Instances& instances, bool shadowed) const {
    const LodGroups3D& groups = view.world->getLodGroups();
    view.groups.assign(groups.getGroups().size(), {});
    for (const std::uint32_t slot : groups.getOrder()) {
        const LodGroups3D::Group& group = groups.getGroups()[slot];
        SeenGroup& seen = view.groups[slot];
        if (group.parent != LodGroups3D::kNone) {
            const std::optional<int> step = getMemberStep(view, group.parent, group.options.lodGroupLevel);
            seen.hidden = !step;
            seen.step = step.value_or(0);
        }

        if (seen.hidden) {
            continue;
        }

        const LodLevels3D::Instance instance{.slot = slot, .generation = group.generation};
        seen.shown = view.groupLevels.choose(instance, pickGroupLevel(view, slot), false);
        if (seen.shown.wanted == seen.shown.level || seen.step != 0) {
            continue;
        }

        const LodPrograms3D::Readiness leaving = askGroup(view, instances, slot, seen.shown.level, shadowed);
        const LodPrograms3D::Readiness readiness = LodPrograms3D::join(leaving, askGroup(view, instances, slot, seen.shown.wanted, shadowed));
        if (readiness != LodPrograms3D::Readiness::Unknown) {
            seen.shown = view.groupLevels.change(instance, seen.shown.wanted, true);
        }
    }
}

// The step at which the members of a group at a level draw, 0 for those that draw in full, or none for those that draw nothing.
std::optional<int> Renderer3D::State::getMemberStep(const View& view, std::uint32_t group, std::uint32_t level) noexcept {
    const SeenGroup& seen = view.groups[group];
    if (seen.hidden) {
        return std::nullopt;
    }

    if (level == seen.shown.level) {
        return seen.step != 0 ? seen.step : seen.shown.step;
    }

    const bool leaves = seen.step == 0 && seen.shown.step > 0 && level == seen.shown.leaving;
    return leaves ? std::optional(-seen.shown.step) : std::nullopt;
}

// Whether the programs of every member that a level of a group draws are known, where a member without programs that leave points out changes at once and holds no other back.
LodPrograms3D::Readiness Renderer3D::State::askGroup(View& view, const RenderWorld3D::Instances& instances, std::uint32_t slot, std::uint32_t level, bool shadowed) const {
    const LodGroups3D& groups = view.world->getLodGroups();
    const LodGroups3D::Group& group = groups.getGroups()[slot];
    const std::uint32_t layers = getSightCamera(view).layers;
    LodPrograms3D::Readiness readiness = LodPrograms3D::Readiness::Ready;
    for (const std::uint32_t member : group.instances) {
        const std::uint32_t place = instances.placesOfSlots[member];
        if (instances.members[member].level == level && instances.visible[place] != 0 && instances.shadowOnly[place] == 0 && (instances.layers[place] & layers) != 0) {
            readiness = LodPrograms3D::join(readiness, askLevel(view, instances, place, std::max(pickLevel(view, instances, place), instances.meshes[place].getLoadedLevel()), shadowed));
        }
    }

    for (const std::uint32_t child : group.groups) {
        if (groups.getGroups()[child].options.lodGroupLevel == level) {
            readiness = LodPrograms3D::join(readiness, askGroup(view, instances, child, pickGroupLevel(view, child), shadowed));
        }
    }

    return readiness;
}

// Whether the programs that a level of an instance fades through are ready, which the frame looks for while nothing is known of them. Instances of one mesh with the same materials fade through the same programs.
LodPrograms3D::Readiness Renderer3D::State::askLevel(View& view, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t level, bool shadowed) const {
    std::uint64_t key = fold(fold(0, instances.meshes[place].getId()), level);
    for (const Material3D& material : instances.materials[place]) {
        key = fold(key, material.getId());
    }

    for (const ViewPass& pass : view.passes) {
        key = fold(key, (pass.layers & instances.layers[place]) != 0 ? pass.material.getId() : 0U);
    }

    const LodPrograms3D::Readiness readiness = view.lodPrograms.getReadiness(key);
    if (readiness == LodPrograms3D::Readiness::Unknown && view.lodPrograms.ask(key)) {
        listInstance(view, instances, place, level, shadowed, Listing::Asked);
    }

    return readiness;
}

// Starts the pipelines that the surfaces of the levels asked for draw through, with and without points left out, and tells which ones still compile. The view asks again once it draws through other programs.
void Renderer3D::State::answerLevels(View& view) {
    View& leader = views[view.leader];
    if (&leader == &view) {
        const std::uint64_t digest = foldPrograms(view);
        if (view.programsDigest != digest) {
            view.programsDigest = digest;
            view.lodPrograms.forget();
        }
    }

    const RenderWorld3D::Instances instances = view.world->getInstances();
    const std::uint64_t surfaceBits = getViewBits(view) | (view.motion.isValid() ? kMotionBit : 0U);
    std::vector<std::string_view> features;
    for (const AskedDraw& asked : leader.askedDraws) {
        LodPrograms3D::Asked& level = leader.lodPrograms.getAsked()[asked.level];
        const Mesh3D& mesh = instances.meshes[asked.draw.place];
        const Material3D& material = getDrawMaterial(leader, instances, asked.draw);
        const graphics::Shader& shader = getSurfaceShader(material);
        const RenderState render = RenderState::of(material.getOptions());
        const MeshState meshState = getMeshState(view, asked.draw, material, false);
        const std::uint64_t color = getColorBits(view, asked.draw, mesh, material);
        const std::uint64_t surface = getSurfaceBits(mesh, material, getPipelineBits(mesh, material, false, false)) | getDrawBits(asked.draw, mesh);
        const bool drawsSurface = drawsGBuffer(view);
        const bool drawsDepth = meshState.depthTest == DepthTest::Equal;
        const bool cuts = findNearestVariant(shader, (color | kMaskBit) & kMeshVariantBits, Pass::View, features).has_value();
        const bool cutsSurface = !(drawsSurface || drawsDepth) || findNearestVariant(shader, (surface | kMaskBit | surfaceBits) & ~(kLayoutBits | kContourNormalsBit), Pass::Surfaces, features).has_value();
        level.refused = level.refused || !cuts || !cutsSurface;

        const gpu::Device& gpu = device.getGpu();
        for (const std::uint64_t mask : {std::uint64_t{0}, std::uint64_t{kMaskBit}}) {
            if (mask != 0 && level.refused) {
                continue;
            }

            level.waits = gpu.getPipelineState(getMeshPipeline(shader, meshState, color | mask, mesh, view)) == gpu::Device::PipelineState::Compiling || level.waits;
            if (drawsSurface) {
                level.waits = gpu.getPipelineState(getSurfacePipeline(shader, surface | mask | surfaceBits, mesh, view, false, false, render)) == gpu::Device::PipelineState::Compiling || level.waits;
            }

            if (drawsDepth) {
                level.waits = gpu.getPipelineState(getSurfacePipeline(shader, surface | mask | getViewBits(view), mesh, view, true, false, render)) == gpu::Device::PipelineState::Compiling || level.waits;
            }
        }

        // A preparation waits for the programs as it waits for those of its draws.
        stats.waitingDraws += view.prepares && level.waits ? 1U : 0U;
    }

    leader.lodPrograms.answer();
}

// What picks the programs of the opaque surfaces of a view besides their meshes and materials.
std::uint64_t Renderer3D::State::foldPrograms(const View& view) const {
    const bool screen = readsScreenLight(view);
    const std::array<bool, 8> traits{view.shadows.hasTiles(), view.shadows.pcss, view.shadows.moments, screen, view.prepassed, view.stencilDepth, drawsGBuffer(view) && view.motion.isValid(), view.coarse};
    std::uint64_t digest = fold(fold(fold(0, getViewBits(view)), static_cast<std::uint64_t>(view.samples)), static_cast<std::uint64_t>(view.format));
    digest = fold(digest, drawsGBuffer(view) ? 1U : 0U);
    for (const bool trait : traits) {
        digest = fold(digest, trait ? 1U : 0U);
    }

    return digest;
}

// Lists the draws of an instance, or of some ranges of its copies, at a level of detail that draws something, at a step of a change of level, where every surface that fades leaves out the points that the other level draws.
bool Renderer3D::State::listInstance(View& view, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t level, bool shadowed, Listing listing, int step, std::span<const CopyRange> ranges) const {
    if (ranges.empty()) {
        takeWhole(view.wholeRanges, instances, place);
        ranges = view.wholeRanges;
    }

    const Mesh3D& mesh = instances.meshes[place];
    const std::vector<Material3D>& materials = instances.materials[place];
    const std::span<const MeshData3D::Submesh> submeshes = mesh.getSubmeshes(level);
    const Camera3D& sight = getSightCamera(view);
    const std::optional<math::Vec3>& sortPoint = instances.sortPoints[place];
    const math::Vec3 sorted = sortPoint ? (instances.transforms[place] * math::Vec4::fromVec3(*sortPoint, 1.0F)).getXyz() : instances.bounds[place].center;
    const float distance = math::Vec3::dot(sorted - sight.position, sight.getForward());
    const bool shows = listing == Listing::Shown;
    const auto fade = static_cast<std::int8_t>(shows ? step : -step);
    bool drawn = false;
    std::optional<std::uint32_t> capped;
    for (std::uint32_t submesh = 0; submesh < submeshes.size(); ++submesh) {
        const Material3D& material = getMaterial(materials, submeshes[submesh].material);
        if (material.getId() == view.without) {
            continue;
        }

        const Draw draw{.place = place, .submesh = submesh, .level = level, .order = instances.arrivals[place], .fade = fade};
        const ClipPlanes3D::Side side = listSubmesh(view, draw, instances, material, {.queue = getDrawQueue(material), .distance = distance, .shadowed = shadowed, .listing = listing, .ranges = ranges});
        drawn = drawn || side != ClipPlanes3D::Side::Cut;
        if (side == ClipPlanes3D::Side::Crossed && !capped && ClipOwners3D::ofSurface(&sight, instances, place, material).findCap() != nullptr) {
            capped = submesh;
        }
    }

    if (shows && capped) {
        listCaps(view, instances, place, level, *capped, ranges);
    }

    // A cloud of splats draws no submesh that a pass could draw again with its material.
    if (instances.splats[place]) {
        return drawn;
    }

    // The passes draw the submeshes again with their materials, in the queue of the material or over every surface.
    for (std::uint32_t pass = 0; pass < view.passes.size(); ++pass) {
        const ViewPass& taken = view.passes[pass];
        if ((instances.layers[place] & taken.layers) == 0) {
            continue;
        }

        const Queue queue = taken.overlay ? Queue::Overlay : getDrawQueue(taken.material);
        for (std::uint32_t submesh = 0; submesh < submeshes.size(); ++submesh) {
            const Material3D& material = getMaterial(materials, submeshes[submesh].material);
            if (material.getId() == view.without || (!taken.tags.empty() && !sharesTag(material.getOptions().tags, taken.tags))) {
                continue;
            }

            const Draw draw{.place = place, .submesh = submesh, .level = level, .order = instances.arrivals[place], .pass = pass + 1, .fade = fade};
            const ClipPlanes3D::Side side = listSubmesh(view, draw, instances, taken.material, {.queue = queue, .distance = distance, .shadowed = shadowed, .listing = listing, .ranges = ranges});
            drawn = drawn || side != ClipPlanes3D::Side::Cut;
        }
    }

    return drawn;
}

// An instance that the clip planes cut away draws nothing, and one that they keep whole draws as if it had none. A preparation draws each instance whole and cut, since a plane may reach it later. The splats of a cloud take no planes.
ClipPlanes3D::Side Renderer3D::State::listSubmesh(View& view, const Draw& draw, const RenderWorld3D::Instances& instances, const Material3D& material, const Listed& listed) const {
    const ClipOwners3D owners = ClipOwners3D::ofSurface(&getSightCamera(view), instances, draw.place, material);
    if (instances.splats[draw.place] || !owners.cuts()) {
        listParts(view, draw, instances, material, listed);
        return ClipPlanes3D::Side::Kept;
    }

    const ClipPlanes3D::Side side = view.prepares ? ClipPlanes3D::Side::Crossed : getClipSide(owners.gather(), instances, draw.place);
    if (side == ClipPlanes3D::Side::Kept || view.prepares) {
        listParts(view, draw, instances, material, listed);
    }

    if (side == ClipPlanes3D::Side::Crossed) {
        Draw clipped = draw;
        clipped.clips = owners.getNumber();
        listParts(view, clipped, instances, material, listed);
    }

    return side;
}

// The first of the materials of an instance that asks for caps gives those of the whole instance, whose body is solid between the faces of all its submeshes. A cap shows from the cut side of its plane alone, which only the views of one eye know ahead.
void Renderer3D::State::listCaps(View& view, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t level, std::uint32_t capped, std::span<const CopyRange> ranges) const {
    const Camera3D& sight = getSightCamera(view);
    const Mesh3D& mesh = instances.meshes[place];
    const Material3D& surface = getMaterial(instances.materials[place], mesh.getSubmeshes(level)[capped].material);
    const ClipOwners3D owners = ClipOwners3D::ofSurface(&sight, instances, place, surface);
    const Material3D& material = *owners.findCap();
    Material3D::checkClipCap(material.getOptions());

    const ClipPlanes3D planes = owners.gather();
    const bool bounded = instances.culled[place] != 0 && !view.prepares;
    const bool severalEyes = view.grouped || view.partner.has_value() || view.prepares;
    const math::Sphere3D& bounds = instances.bounds[place];
    const math::Sphere3D body = bounded ? bounds : math::Sphere3D{bounds.center, ClipCap3D::kReach};
    const std::size_t listed = view.caps.size();
    for (std::size_t index = 0; index < planes.getPlanes().size(); ++index) {
        if (bounded && !ClipCap3D::closes(planes, index, body)) {
            continue;
        }

        // An instance that teleported takes its cap along without motion.
        ClipGroups3D::Frame anchor = owners.findFrame(index, view.world->getOrigin());
        if (instances.teleported[place] != 0) {
            anchor.before = anchor.now;
        }

        const ClipCap3D shape(material, planes, index, anchor, body);
        const bool faces = sight.projection == Camera3D::Projection::Orthographic ? shape.facesDirection(sight.getForward()) : shape.facesPoint(sight.position);
        if (faces || severalEyes) {
            view.caps.push_back({.shape = shape, .submesh = capped});
            listCapDraws(view, instances, place, level, ranges, severalEyes);
        }
    }

    const std::size_t added = view.caps.size() - listed;
    if (added == 0) {
        return;
    }

    view.stencilDraws += added;
    view.digest = fold(fold(view.digest, place), added);
    if (foldSurface(view.digest, mesh, material)) {
        askLevels(view, {.sphere = bounds}, material);
    }

    view.readsTime = view.readsTime || readsTime(material);
    if (const std::optional<lighting3d::Environment3D>& environment = material.getOptions().reflectionEnvironment) {
        takeReflectionEnvironment(view, *environment);
    }
}

// The draws of the last cap of the view.
void Renderer3D::State::listCapDraws(View& view, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t level, std::span<const CopyRange> ranges, bool wipes) {
    const auto cap = static_cast<std::uint32_t>(view.caps.size() - 1);
    const std::span<const MeshData3D::Submesh> submeshes = instances.meshes[place].getSubmeshes(level);
    for (const CopyRange& range : ranges) {
        for (std::uint32_t submesh = 0; submesh < submeshes.size(); ++submesh) {
            if (getMaterial(instances.materials[place], submeshes[submesh].material).getId() != view.without) {
                view.capDraws.push_back({.key = range.mirrored ? ShadowPlanner3D::kMirroredKey : 0U, .place = place, .submesh = submesh, .level = level, .part = Part::CapMarks, .range = range, .clips = kCapClips | (cap * 2U), .cap = cap});
            }
        }
    }

    const bool cut = !view.caps.back().shape.getCut().empty();
    view.capDraws.push_back({.place = place, .part = Part::CapFace, .clips = cut ? kCapClips | (cap * 2U + 1U) : 0U, .cap = cap});
    if (cut || wipes) {
        view.capDraws.push_back({.place = place, .part = Part::CapWipe, .cap = cap});
    }
}

// Each cap of the view takes the next quad of the frame. A device without a depth that holds a stencil draws no caps, which `measureSurfaces` tells as it does for the materials with a stencil.
void Renderer3D::State::prepareCaps(View& view) {
    if (!deviceSupport.getStencilDepthFormat()) {
        view.caps.clear();
        view.capDraws.clear();
        return;
    }

    const auto first = static_cast<std::uint32_t>(capQuads.size());
    for (const Cap& cap : view.caps) {
        capQuads.push_back(cap.shape.getQuad());
    }

    for (Draw& draw : view.capDraws) {
        if (draw.part != Part::CapMarks) {
            draw.submesh = first + draw.cap;
        }
    }
}

// The mesh of the quads grows to hold those of the frame and takes them only when they changed.
void Renderer3D::State::writeCapQuads() {
    if (capQuads.empty() || (capMesh.isValid() && capQuads == writtenCapQuads)) {
        return;
    }

    if (!capMesh.isValid() || capMesh.getSubmeshes().size() < capQuads.size()) {
        constexpr std::size_t kFewest = 16;
        capData = ClipCap3D::makeQuads(std::max(kFewest, capQuads.size() * 2));
        capMesh = Mesh3D::create(device, capData, {.dynamic = true, .label = "haylen-cap-quads3d"});
    }

    ClipCap3D::placeQuads(capQuads, capData);
    capMesh.updateVertices(device, capData, 0);
    writtenCapQuads.assign(capQuads.begin(), capQuads.end());
}

// An opaque surface that planes cross draws among the masked ones, whose edges take the share of the samples that the cut leaves, so it hides nothing before it draws.
void Renderer3D::State::listParts(View& view, Draw draw, const RenderWorld3D::Instances& instances, const Material3D& material, const Listed& listed) const {
    const Mesh3D& mesh = instances.meshes[draw.place];
    const bool cloud = instances.splats[draw.place].has_value();
    const Queue queue = draw.clips != 0 && listed.queue == Queue::Opaque ? Queue::Mask : listed.queue;
    draw.key = makeKey(queue, getPipelineBits(mesh, material, listed.shadowed, false) | (draw.clips != 0 ? kMaskBit : 0U), mesh, material, listed.distance);
    if (material.drawsSurface() || cloud) {
        listSurface(view, draw, instances, material, listed.listing, listed.ranges);
    }

    if (listed.listing != Listing::Shown || cloud) {
        return;
    }

    if (material.hasContour() && queue != Queue::Overlay) {
        listContour(view, draw, listed.ranges);
    }

    if (material.hasWireframe()) {
        listWireframe(view, draw, instances, material, queue, listed.distance, listed.ranges);
    }
}

// Opaque and masked surfaces fade between two levels, while the blended ones, those without tone mapping and those over every surface show the level that comes from its first step, as the contours and the wireframes do.
void Renderer3D::State::listSurface(View& view, Draw draw, const RenderWorld3D::Instances& instances, const Material3D& material, Listing listing, std::span<const CopyRange> ranges) const {
    const bool fades = getDrawQueue(draw) <= Queue::Mask && !isUntoned(material) && !isCloud(instances, draw);
    if (listing == Listing::Shown) {
        draw.fade = fades ? draw.fade : std::int8_t{0};
        listDraw(view, draw, instances, material, ranges);
        return;
    }

    if (!fades) {
        return;
    }

    if (listing == Listing::Leaving) {
        listDraw(view, draw, instances, material, ranges);
        return;
    }

    for (const CopyRange& range : ranges) {
        view.askedDraws.push_back({.draw = draw, .level = view.lodPrograms.getAsked().size() - 1});
        view.askedDraws.back().draw.key |= range.mirrored ? ShadowPlanner3D::kMirroredKey : 0U;
    }
}

// A view that prepares draws one instance for all those that share a mesh, materials, layers and shadows, at every level of detail, whether it is hidden, far away or out of sight, so the work follows the assets of the world and never the count of its instances.
void Renderer3D::State::listPrepared(View& view, const RenderWorld3D::Instances& instances, bool shadowed) const {
    const std::uint32_t layers = getSightCamera(view).layers;
    std::unordered_set<std::uint64_t> listed;
    view.prepared.clear();
    for (std::uint32_t place = 0; place < instances.meshes.size(); ++place) {
        const RenderWorld3D::Batch& batch = instances.batches[place];
        if (batch.batched && batch.shown == 0) {
            continue;
        }

        const Mesh3D& mesh = instances.meshes[place];
        const bool drawn = instances.shadowOnly[place] == 0 && (instances.layers[place] & layers) != 0;
        const bool grouped = instances.getMember(place) != nullptr;
        const std::array<bool, 6> traits{drawn, grouped, instances.castsShadows[place] != 0, instances.outlines[place].has_value(), instances.getCopyCount(place, false) != 0, instances.getCopyCount(place, true) != 0};
        std::uint64_t key = fold(fold(0, mesh.getId()), instances.layers[place]);
        for (const bool trait : traits) {
            key = fold(key, trait ? 1U : 0U);
        }

        for (const Material3D& material : instances.materials[place]) {
            key = fold(key, material.getId());
        }

        if (!listed.insert(key).second) {
            continue;
        }

        for (std::uint32_t level = 0; level <= mesh.getLods().size(); ++level) {
            if (mesh.getSubmeshes(level).empty()) {
                continue;
            }

            view.prepared.push_back({.place = place, .level = level});
            if (drawn) {
                ++view.instances;
                view.lodDraws += level > 0 ? 1U : 0U;
                listInstance(view, instances, place, level, shadowed);
            }
        }

        // The levels of the mesh and of its group fade through programs of their own, which the preparation waits for too.
        if (drawn && (grouped || !mesh.getLods().empty()) && getSightCamera(view).lodFadeDuration > 0.0F && shaders.getFeatures().has(Features3D::kAlphaMask)) {
            for (std::uint32_t level = 0; level <= mesh.getLods().size(); ++level) {
                askLevel(view, instances, place, level, shadowed);
            }
        }
    }
}

// The jobs of the job system test the instances of a large world, each a span of them, and a small world tests all of its own in the job of its view. An instance that takes no culling skips the tests of the frustum and the occluders.
void Renderer3D::State::classify(View& view, const RenderWorld3D::Instances& instances) const {
    const math::Mat4& viewProjection = view.grouped ? view.planningViewProjection : view.viewProjection;
    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(viewProjection, depth.depthRange);
    const Camera3D& sight = getSightCamera(view);
    view.verdicts.resize(instances.meshes.size());
    // clang-format off
    jobs.parallelFor(0, view.verdicts.size(), kClassifiedInstances, [&](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            const auto place = static_cast<std::uint32_t>(index);
            const RenderWorld3D::Batch& batch = instances.batches[place];
            Verdict& verdict = view.verdicts[place];
            verdict = Verdict::Hidden;
            if (instances.visible[place] == 0 || instances.shadowOnly[place] != 0 || (instances.layers[place] & sight.layers) == 0 || (batch.batched && batch.shown == 0)) {
                continue;
            }

            if (view.cells && !drawsInCell(view, instances, place)) {
                continue;
            }

            const LodGroups3D::Member* member = instances.getMember(place);
            if (member != nullptr && !getMemberStep(view, member->group, member->level)) {
                continue;
            }

            const math::Sphere3D drawn = getDrawnBounds(view, instances, place, viewProjection);
            const bool culled = instances.culled[place] != 0;
            if (culled && frustum.classify(drawn) == math::Frustum3D::Containment::Outside) {
                verdict = Verdict::Outside;
                continue;
            }

            const float range = math::Vec3::distance(instances.bounds[place].center, sight.position);
            const math::Vec2 drawDistance = instances.drawDistances[place];
            if (range < drawDistance.x || range > drawDistance.y) {
                verdict = Verdict::Distant;
                continue;
            }

            verdict = culled && isOccluded(view, instances, place, drawn) ? Verdict::Occluded : Verdict::Visible;
        }
    });
    // clang-format on
}

// The share of an instance is measured on the narrower side of the view, whose projection scale is the larger one, so a tall view and a wide view that see the same angle across their narrower side pick the same level. A view of a part of an image, whose projection enlarges the part, measures the share on the whole image, so the tiles of a capture and the pixel of a pick draw the levels of the whole view.
float Renderer3D::State::getProjectionScale(const View& view) noexcept {
    const math::Mat4& projection = view.grouped ? view.groupProjection : view.projection;
    const float across = static_cast<float>(view.width) / static_cast<float>(view.tile.width);
    const float down = static_cast<float>(view.height) / static_cast<float>(view.tile.height);
    return std::max(projection.get(0, 0) * across, projection.get(1, 1) * down);
}

float Renderer3D::State::getShare(const View& view, const math::Sphere3D& bounds, float scale) noexcept {
    const Camera3D& sight = getSightCamera(view);
    const math::Mat4& projection = view.grouped ? view.groupProjection : view.projection;
    const bool perspective = projection.get(3, 3) == 0.0F;
    return bounds.radius * scale / (perspective ? std::max(math::Vec3::distance(bounds.center, sight.position), sight.nearPlane) : 1.0F);
}

// The programs that cull copies write the places they keep and the arguments of the draws, and read the records and the places of a draw.
bool Renderer3D::State::cullsCopies(const gpu::Device::Capabilities& capabilities) noexcept {
    return capabilities.compute && capabilities.indirectBuffers && capabilities.maxComputeStorageBuffers >= 4;
}

// The surfaces of a view hide its copies on a device whose compute programs read the depth pyramid beside the other buffers. The views of a group camera share their draws and each sees past the occluders from its own eye, so they test the frustum of the group alone.
bool Renderer3D::State::hidesCopies(const View& view) const noexcept {
    const gpu::Device::Capabilities& capabilities = device.getGpu().getCapabilities();
    return view.camera.occlusionCulling && !view.grouped && capabilities.maxComputeStorageBuffers >= 5 && deviceSupport.samplesDepth();
}

// The surfaces that hide the most of a view are its opaque ones that write their depth as they stand, whatever the stencil holds, and cover a large share of it, the largest first, each with the level of detail that the view draws, so the depth they leave is the depth of the frame itself. No app asks for a surface to hide copies, so one whose shader draws no depth alone, such as a sky, is never picked.
void Renderer3D::State::collectOccluders(View& view, const RenderWorld3D::Instances& instances) const {
    std::vector<std::pair<float, std::uint32_t>>& shares = view.occluderShares;
    shares.clear();
    const float scale = getProjectionScale(view);
    for (std::uint32_t index = 0; index < view.draws.size(); ++index) {
        const Draw& draw = view.draws[index];
        if (getDrawQueue(draw) != Queue::Opaque) {
            break;
        }

        const Material3D& material = getDrawMaterial(view, instances, draw);
        const Material3D::Options& options = material.getOptions();
        const bool plain = draw.pass == 0 && draw.part == Part::Surface && draw.shells == 0 && draw.fade == 0 && !instances.batches[draw.place].batched && !instances.splats[draw.place];
        if (!plain || draw.copies >= InstanceCulling3D::kMinCopies || isUntoned(material) || !material.hasCaster() || !writesDepth(options) || options.depthTest != Material3D::DepthTest::Nearer || options.stencil) {
            continue;
        }

        const Mesh3D& mesh = instances.meshes[draw.place];
        const std::optional<IndexRange> range = getIndexRange(mesh, mesh.getSubmeshes(draw.level)[draw.submesh]);
        if (!range || range->count > kMaxOccluderIndices / draw.copies) {
            continue;
        }

        float share = 0.0F;
        for (std::uint32_t member = 0; member < draw.copies; ++member) {
            const std::uint32_t place = draw.copies > 1 ? view.stream.runPlaces[draw.first + member] : draw.place;
            share = std::max(share, getShare(view, instances.bounds[place], scale));
        }

        if (share >= kOccluderShare) {
            shares.emplace_back(share, index);
        }
    }

    // clang-format off
    std::ranges::sort(shares, [](const std::pair<float, std::uint32_t>& lhs, const std::pair<float, std::uint32_t>& rhs) {
        return lhs.first != rhs.first ? lhs.first > rhs.first : lhs.second < rhs.second;
    });
    // clang-format on
    for (std::size_t index = 0; index < std::min(shares.size(), kMaxOccluders); ++index) {
        Draw draw = view.draws[shares[index].second];
        draw.arguments = 0;
        draw.joined = 0;
        draw.follows = false;
        view.occluderDraws.push_back(draw);
    }
}

// A view asks for the programs that cull copies only once a surface or a caster of it draws many.
void Renderer3D::State::askCulling(View& view, const RenderWorld3D::Instances& instances) const {
    view.occluderDraws.clear();
    view.culls = false;
    view.hides = false;
    if (cullingPrograms.empty()) {
        return;
    }

    const auto many = [&](const Draw& draw) { return getCullingCopies(draw, instances) >= InstanceCulling3D::kMinCopies; };
    const bool surfaces = std::ranges::any_of(view.draws, many);
    bool shadows = false;
    for (std::size_t tile = 0; tile < view.shadows.cascadeCount && !shadows; ++tile) {
        shadows = std::ranges::any_of(view.casters[tile], many) || std::ranges::any_of(view.transparentCasters[tile], many);
    }

    view.culls = surfaces || shadows;
    view.hides = surfaces && hidesCopies(view);
}

// A program is made on the frame thread, so the views that culled side by side wait for it to ask. The programs decide only which copies a view cannot see, so while they compile the view draws every copy and shows the same image.
void Renderer3D::State::prepareCulling() {
    for (std::size_t index = 0; index < viewCount; ++index) {
        View& view = views[index];
        if (view.leader != index) {
            view.culls = false;
            view.hides = false;
            continue;
        }

        view.culls = view.culls && isCullingReady(InstanceCulling3D::Test::Planes);
        view.hides = view.culls && view.hides && isCullingReady(InstanceCulling3D::Test::Occluders);
    }
}

// The copies of the batches that a view sees, and those of its cascades of shadows, leave their culling to the GPU, while the CPU culled every instance of a run by the frustum already, so a run goes to the GPU only where occluders may hide its instances. A cascade tests the four planes of its sides, since a caster in front of its near plane still casts into it.
void Renderer3D::State::listCulling(View& view) const {
    const RenderWorld3D::Instances instances = view.world->getInstances();
    if (view.hides) {
        collectOccluders(view, instances);
    }

    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(view.grouped ? view.planningViewProjection : view.viewProjection, depth.depthRange);
    for (Draw& draw : view.draws) {
        if (getDrawQueue(draw) > Queue::Mask) {
            break;
        }

        // A hidden surface with a stencil still changes the stencil where its test of depth fails.
        const Material3D::Options& options = getDrawMaterial(view, instances, draw).getOptions();
        const bool hides = !view.occluderDraws.empty() && options.depthTest == Material3D::DepthTest::Nearer && !options.stencil;
        cullDraw(draw, view.stream, instances, frustum.getPlanes(), hides ? InstanceCulling3D::Test::Occluders : InstanceCulling3D::Test::Planes, false);
    }

    for (std::size_t tile = 0; tile < view.shadows.cascadeCount; ++tile) {
        const math::Frustum3D reach = math::Frustum3D::fromMatrix(view.shadows.cascades[tile].viewProjection, depth.depthRange);
        for (std::vector<Draw>* casters : {&view.casters[tile], &view.transparentCasters[tile]}) {
            for (Draw& draw : *casters) {
                cullDraw(draw, view.stream, instances, reach.getPlanes().first(4), InstanceCulling3D::Test::Planes, true);
            }
        }
    }
}

// How many copies of a draw the GPU may cull: those of a batch or of a run, but none of a draw in shells, of a contour, of a cloud, of the joined draws of a pool or of a mesh that bends, whose copies reach past the sphere of the mesh as it was made.
std::uint32_t Renderer3D::State::getCullingCopies(const Draw& draw, const RenderWorld3D::Instances& instances) {
    if (draw.shells > 0 || draw.part == Part::Contour || draw.joined > 0 || draw.follows || instances.splats[draw.place] || getDeformBits(instances.meshes[draw.place]) != 0) {
        return 0;
    }

    return getDrawnCopies(draw, instances);
}

void Renderer3D::State::cullDraw(Draw& draw, Stream& stream, const RenderWorld3D::Instances& instances, std::span<const math::Plane3D> planes, InstanceCulling3D::Test test, bool casts) {
    const bool batched = instances.batches[draw.place].batched;
    const std::uint32_t copies = getCullingCopies(draw, instances);
    if (copies < InstanceCulling3D::kMinCopies || copies > InstanceCulling3D::kMaxCopies || (!batched && test == InstanceCulling3D::Test::Planes)) {
        return;
    }

    const std::span<const std::uint32_t> places = batched ? std::span(&draw.place, 1) : std::span<const std::uint32_t>(stream.runPlaces).subspan(draw.first, draw.copies);
    const Mesh3D& mesh = instances.meshes[draw.place];
    const std::optional<IndexRange> range = getIndexRange(mesh, mesh.getSubmeshes(draw.level)[draw.submesh]);
    if (!range || std::ranges::any_of(places, [&](std::uint32_t place) { return instances.culled[place] == 0; })) {
        return;
    }

    InstanceCulling3D::Task task{.test = test, .casts = casts, .batched = batched, .listed = draw.range.listed, .place = draw.place, .first = batched ? getFirstCopy(draw, instances) : draw.first, .count = copies, .sphere = mesh.getSphere(), .planeCount = std::min(planes.size(), InstanceCulling3D::kMaxPlanes), .firstIndex = range->first, .indexCount = range->count};
    std::ranges::copy(planes.first(task.planeCount), task.planes.begin());
    draw.culling = stream.culling.add(task) + 1;
}

// Adds the draws of a caster of a tile whose frustum it has, with the shells of its material, unless clip planes cut the caster away. The blocks of a batch cast by the ranges of those that the tile reaches at the level of the caster, which the submeshes of the level share.
void Renderer3D::State::addCaster(std::vector<Draw>& casters, Stream& stream, const ShadowPlanner3D::Caster& caster, const math::Frustum3D& frustum, const RenderWorld3D::Instances& instances) const {
    const MeshData3D::Submesh& submesh = instances.meshes[caster.place].getSubmeshes(caster.level)[caster.submesh];
    const Material3D& material = getMaterial(instances.materials[caster.place], submesh.material);
    const ClipPlanes3D::Side side = getCasterSide(instances, caster.place, material);
    if (side == ClipPlanes3D::Side::Cut) {
        return;
    }

    const Draw draw{.key = caster.key, .place = caster.place, .submesh = caster.submesh, .level = caster.level, .shells = static_cast<std::uint32_t>(material.getShells()), .clips = side == ClipPlanes3D::Side::Crossed ? ClipOwners3D::ofShadow(instances, caster.place, material).getNumber() : 0U};
    if (!instances.drawsBlocks(caster.place)) {
        casters.push_back(draw);
        return;
    }

    auto found = std::ranges::find_if(stream.casts, [&caster](const CastBlocks& cast) { return cast.place == caster.place && cast.level == caster.level; });
    if (found == stream.casts.end()) {
        const std::span<const CopyBlocks3D::Block> blocks = instances.batches[caster.place].blocks.getBlocks();
        stream.chosenBlocks.clear();
        for (std::uint32_t index = 0; index < blocks.size(); ++index) {
            if (blocks[index].level == caster.level && ShadowPlanner3D::reachesBlock(instances, caster.place, blocks[index], frustum)) {
                stream.chosenBlocks.push_back(index);
            }
        }

        const auto first = static_cast<std::uint32_t>(stream.castRanges.size());
        takeBlocks(stream, instances, caster.place, stream.castRanges);
        stream.casts.push_back({.place = caster.place, .level = caster.level, .first = first, .count = static_cast<std::uint32_t>(stream.castRanges.size()) - first});
        found = std::prev(stream.casts.end());
    }

    for (const CopyRange& range : std::span<const CopyRange>(stream.castRanges).subspan(found->first, found->count)) {
        if (range.mirrored == isMirrored(draw)) {
            casters.push_back(draw);
            casters.back().range = range;
        }
    }
}

// The casters of a cascade become draws, and the digest of the view folds in each one and its surface.
void Renderer3D::State::gatherCasters(View& view, std::size_t tile, std::span<const ShadowPlanner3D::Caster> planned, std::vector<Draw>& casters) const {
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(view.shadows.cascades[tile].viewProjection, depth.depthRange);
    view.stream.casts.clear();
    view.stream.castRanges.clear();
    for (const ShadowPlanner3D::Caster& caster : planned) {
        if (view.cells && !drawsInCell(view, instances, caster.place)) {
            continue;
        }

        const std::size_t listed = casters.size();
        addCaster(casters, view.stream, caster, frustum, instances);
        for (const Draw& draw : std::span<const Draw>(casters).subspan(listed)) {
            view.digest = fold(fold(view.digest, draw.range.first), draw.range.count);
        }

        const Mesh3D& mesh = instances.meshes[caster.place];
        const Material3D& material = getMaterial(instances.materials[caster.place], mesh.getSubmeshes(caster.level)[caster.submesh].material);
        view.digest = fold(fold(fold(fold(view.digest, tile), caster.place), caster.submesh), caster.level);
        if (foldSurface(view.digest, mesh, material)) {
            askCutoutLevels(material);
        }
    }
}

// Draws of equal keys keep the order in which their instances joined the world. A blended instance draws its submeshes together, in their order, each with its wireframe right after it, and the other draws of equal keys go by level of detail and submesh first, so the instances that share a submesh at one level, a mesh and a material lie next to each other.
void Renderer3D::State::sortDraws(std::vector<Draw>& draws) {
    // clang-format off
    std::ranges::sort(draws, [](const Draw& lhs, const Draw& rhs) {
        if (lhs.key != rhs.key) {
            return lhs.key < rhs.key;
        }

        const bool blended = (lhs.key >> 62U) >= static_cast<std::uint64_t>(Queue::Blend);
        if (blended) {
            if (lhs.order != rhs.order) {
                return lhs.order < rhs.order;
            }

            return lhs.submesh != rhs.submesh ? lhs.submesh < rhs.submesh : lhs.part < rhs.part;
        }

        if (lhs.level != rhs.level) {
            return lhs.level < rhs.level;
        }

        if (lhs.submesh == rhs.submesh && lhs.fade != rhs.fade) {
            return lhs.fade < rhs.fade;
        }

        if (lhs.submesh == rhs.submesh && lhs.clips != rhs.clips) {
            return lhs.clips < rhs.clips;
        }

        return lhs.submesh != rhs.submesh ? lhs.submesh < rhs.submesh : lhs.order < rhs.order;
    });
    // clang-format on
}

// A view of a group camera takes what the view that leads the group culled, chose and planned through the sight of the group: its draws in their order with the runs of its stream, its lights with their tiles of the shadow atlas, whose shadows the leader draws, and its counts. Its own camera gives the eye of its lights, its clusters and its contact shadows.
void Renderer3D::State::follow(View& view, const View& leader) const {
    planner.begin(view.shadows, view.camera, leader.shadows.quality, leader.shadows.shares);
    view.draws = leader.draws;
    view.caps = leader.caps;
    view.capDraws = leader.capDraws;
    view.hiddenLevels = leader.hiddenLevels;
    view.passes = leader.passes;
    view.instances = leader.instances;
    view.culled = leader.culled;
    view.distanceCulled = leader.distanceCulled;
    view.occlusionCulled = leader.occlusionCulled;
    view.lodDraws = leader.lodDraws;
    view.blendedDraws = leader.blendedDraws;
    view.untonedDraws = leader.untonedDraws;
    view.stencilDraws = leader.stencilDraws;
    view.transmissiveDraws = leader.transmissiveDraws;
    view.softDraws = leader.softDraws;
    view.splatDraws = leader.splatDraws;
    view.readsTime = leader.readsTime;

    // The view draws what its leader draws, with the background and the effects of its own camera.
    view.previousDigest = view.digest;
    view.digest = leader.digest;
    foldCamera(view);

    view.stream.clear();
    for (std::vector<Draw>& casters : view.casters) {
        casters.clear();
    }

    for (std::vector<Draw>& casters : view.transparentCasters) {
        casters.clear();
    }

    view.weightedDraws = 0;
    const RenderWorld3D::Instances instances = view.world->getInstances();
    for (const Draw& draw : view.draws) {
        view.weightedDraws += isWeighted(view, instances, draw, getDrawMaterial(view, instances, draw)) ? 1U : 0U;
    }

    view.decals = leader.decals;
    view.decalsCut = leader.decalsCut;
    view.reflectionProbes = leader.reflectionProbes;
    view.reflectionProbesCut = leader.reflectionProbesCut;
    view.lightProbeGrids = leader.lightProbeGrids;
    view.lightProbeGridsCut = leader.lightProbeGridsCut;
    view.fogVolumes = leader.fogVolumes;
    view.fogVolumesCut = leader.fogVolumesCut;
    view.receiverLayers = leader.receiverLayers;
    view.lightCandidates = leader.lightCandidates;
    view.lightsCut = leader.lightsCut;
    view.shadowLights = leader.shadowLights;
    const std::size_t taken = leader.lightCandidates.size() - leader.lightsCut;
    writeLights(view, taken);
    for (std::size_t index = 0; index < taken; ++index) {
        view.lightRecords[index].extra[2] = leader.lightRecords[index].extra[2];
    }

    assignContactShadows(view, taken);
    assignScreenShadows(view, taken);
}

const Camera3D& Renderer3D::State::getSightCamera(const View& view) noexcept {
    return view.grouped ? view.group : view.camera;
}

// The planes that cut a draw of a view, those of its sight, its clip groups and its material, or none for a draw that no plane crosses.
ClipPlanes3D Renderer3D::State::getDrawClip(const View& view, const RenderWorld3D::Instances& instances, const Draw& draw, const Material3D& material) {
    if (isCap(draw)) {
        const ClipCap3D& shape = view.caps[draw.cap].shape;
        return draw.part == Part::CapMarks ? shape.getPlane() : draw.part == Part::CapFace ? shape.getCut() : ClipPlanes3D{};
    }

    return draw.clips != 0 ? ClipOwners3D::ofSurface(&getSightCamera(view), instances, draw.place, material).gather() : ClipPlanes3D{};
}

// The draws of a view of a group camera are those of the view leading it, so they draw the runs of its stream.
const Renderer3D::State::Stream& Renderer3D::State::getStream(const View& view) const noexcept {
    return views[view.leader].stream;
}

// A view of a group camera draws the occluders of the layers that the group sees through its own eye.
void Renderer3D::State::drawOccluders(View& view) const {
    if (!getSightCamera(view).occlusionCulling) {
        return;
    }

    const float aspect = static_cast<float>(view.width) / static_cast<float>(view.height);
    view.occluders.draw({.viewMatrix = view.viewMatrix, .projection = view.projection, .depthRange = depth.depthRange, .layers = getSightCamera(view).layers, .aspect = aspect}, view.world->getOccluders(), jobs);
}

// The views that share the draws of the view leading them skip an instance only when the occluders hide it from the eye of every one of them. An instance with an outline or under a pass over every surface shows through what hides it, so occluders never skip it.
bool Renderer3D::State::isOccluded(const View& view, const RenderWorld3D::Instances& instances, std::uint32_t place, const math::Sphere3D& drawn) const noexcept {
    if (!getSightCamera(view).occlusionCulling || instances.outlines[place]) {
        return false;
    }

    // clang-format off
    if (std::ranges::any_of(view.passes, [&](const ViewPass& pass) { return pass.overlay && (pass.layers & instances.layers[place]) != 0; })) {
        return false;
    }

    return std::ranges::all_of(std::span(views).first(viewCount), [&](const View& other) {
        return other.leader != view.leader || other.occluders.hides(drawn);
    });
    // clang-format on
}

// Each view orders the splats of its clouds for its own eye once every view culled, without the jitter of its antialiasing, so the order of a still view stays, and the views of a group camera draw the clouds in the order of the view leading them.
void Renderer3D::State::orderSplats() {
    for (std::size_t index = 0; index < viewCount; ++index) {
        View& view = views[index];
        if (view.leader != index || view.splatDraws == 0 || view.picks) {
            continue;
        }

        if (!splatDrawer) {
            splatDrawer.emplace(device, shaders, depth.reversedDepth);
        }

        const SplatOrders3D::Sorts sorts = splatDrawer->getSorts(composer, jobs);
        const Camera3D& camera = getSightCamera(view);
        SplatKeys3D::Sight sight{.viewProjection = view.grouped ? view.planningViewProjection : view.steadyProjection * view.viewMatrix, .depthRange = depth.depthRange, .eye = camera.position};
        if (camera.projection == Camera3D::Projection::Orthographic) {
            sight.along = camera.getForward();
        }

        const RenderWorld3D::Instances instances = view.world->getInstances();
        for (const Draw& draw : view.draws) {
            if (isCloud(instances, draw)) {
                sight.model = instances.transforms[draw.place];
                view.splatOrders.order(sorts, getInstanceKey(instances, draw.place), *instances.splats[draw.place], sight);
            }
        }
    }

    // The orders of the clouds that no view of the frame draws leave with their handles of the clouds, those of the slots that no view takes included.
    for (View& view : views) {
        view.splatOrders.endFrame();
    }
}

bool Renderer3D::State::isCloud(const RenderWorld3D::Instances& instances, const Draw& draw) noexcept {
    return instances.splats[draw.place].has_value();
}

// A slot that an instance left names another instance with its next generation.
std::uint64_t Renderer3D::State::getInstanceKey(const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept {
    const std::uint32_t slot = instances.slots[place];
    return (static_cast<std::uint64_t>(instances.generations[slot]) << 32U) | slot;
}

// The end of the run of clouds of one color space that the draw at the place starts, whose splats blend in one layer, since no other surface draws between them.
std::size_t Renderer3D::State::findCloudsEnd(const View& view, const RenderWorld3D::Instances& instances, std::size_t first) {
    const SplatData3D::ColorSpace colorSpace = instances.splats[view.draws[first].place]->getColorSpace();
    std::size_t end = first + 1;
    while (end < view.draws.size() && isCloud(instances, view.draws[end]) && instances.splats[view.draws[end].place]->getColorSpace() == colorSpace) {
        ++end;
    }

    return end;
}

// A view without clouds and the second eye of a pair that draws in one pass of two views keep no layer.
void Renderer3D::State::prepareSplats(View& view) {
    if (view.splatDraws == 0 || view.eyeLayer == 1) {
        view.splatLayer = {};
        view.splatSamples = {};
        return;
    }

    const int layers = getViews(view);
    const gpu::Device::PixelFormat format = deviceSupport.getSplatFormat(view.samples);
    degradations.add(Degradation3D::Kind::Splats, format == gpu::Device::PixelFormat::Rgba8 ? view.splatDraws : 0, deviceSupport.getReason(Degradation3D::Kind::Splats), core::Log::Level::Info);
    const bool kept = view.splatLayer.isValid() && view.splatWidth == view.width && view.splatHeight == view.height && view.splatSampleCount == view.samples && view.splatLayers == layers;
    if (kept) {
        return;
    }

    view.splatWidth = view.width;
    view.splatHeight = view.height;
    view.splatSampleCount = view.samples;
    view.splatLayers = layers;
    view.splatLayer = makeStepImage(view, view.width, view.height, format, "haylen-splats3d");
    view.splatSamples = {};
    if (view.samples > 1) {
        view.splatSamples = device.makeImage({.width = view.width, .height = view.height, .sampleCount = view.samples, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .transient = true, .label = "haylen-splats3d-samples"});
    }
}

SplatDrawer3D::Look Renderer3D::State::getSplatLook(const View& view) const {
    SplatDrawer3D::Look look{.views = getViews(view), .parallel = view.camera.projection == Camera3D::Projection::Orthographic, .width = view.width, .height = view.height, .depthNumbers = view.depthNumbers, .logDepth = view.logarithmicDepth ? view.logDepth : std::array<float, 4>{}, .lights = view.lightsBuffer.getGpuBuffer(), .fogCells = getFogCells(view)};
    look.eyes[0] = {.viewProjection = view.viewProjection, .position = view.camera.position};
    if (view.eyeLayer == 0) {
        const View& second = views[*view.partner];
        look.eyes[1] = {.viewProjection = second.viewProjection, .position = second.camera.position};
    }

    return look;
}

// The clouds of a run draw from the farthest to the nearest into the layer of the view, against the depth of the surfaces that the view drew before them, and blend there in their own color space.
void Renderer3D::State::drawSplats(const View& view, std::size_t first, std::size_t end) {
    const bool resolves = view.samples > 1;
    const gpu::Device::ColorAttachment layer{.image = resolves ? view.splatSamples.get() : view.splatLayer.get(), .load = gpu::Device::Load::Clear, .store = resolves ? gpu::Device::Store::Discard : gpu::Device::Store::Store, .clear = math::Color::transparent(), .resolve = resolves ? view.splatLayer.get() : gpu::Device::Image{}};
    const gpu::Device::DepthStencilAttachment depthAttachment = getViewDepth(view, false, false);
    composer.beginPass({.colors = std::span(&layer, 1), .depthStencil = depthAttachment, .label = "haylen-splats3d-pass", .views = getViews(view)});
    ++stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    device.getGpu().applyViewport(pixels);
    device.getGpu().applyScissor(pixels);
    const SplatDrawer3D::Look look = getSplatLook(view);
    const SplatDrawer3D::Target target{.format = deviceSupport.getSplatFormat(view.samples), .depthFormat = view.depthFormat, .samples = view.samples};
    for (std::size_t index = first; index < end; ++index) {
        drawCloud(view, view.draws[index], look, SplatDrawer3D::Part::Color, target);
    }

    composer.endPass();
}

// A cloud whose pipeline still compiles counts as a draw that waits, as a surface does.
void Renderer3D::State::drawCloud(const View& view, const Draw& draw, const SplatDrawer3D::Look& look, SplatDrawer3D::Part part, const SplatDrawer3D::Target& target) {
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const SplatOrders3D::Entry& order = views[view.leader].splatOrders.get(getInstanceKey(instances, draw.place));
    if (splatDrawer->draw(order, instances.transforms[draw.place], instances.tints[draw.place], look, part, target)) {
        ++stats.drawCalls;
        ++stats.pipelineChanges;
        return;
    }

    ++stats.waitingDraws;
}

// The layer covers the light of the view, or of both eyes at once, in the pass of its blended surfaces that runs.
void Renderer3D::State::laySplats(const View& view, SplatData3D::ColorSpace colorSpace, bool adds) {
    splatDrawer->lay({.image = view.splatLayer.get(), .colorSpace = colorSpace, .compresses = view.compresses, .adds = adds, .format = view.format, .depthFormat = view.depthFormat, .samples = view.samples, .views = getViews(view)});
    ++stats.drawCalls;
    ++stats.pipelineChanges;
}

// A group keeps the level that the view shows it at. A draw of a run keeps the level of every instance of the run, an instance whose level changes keeps the one that comes, an instance at a level that draws nothing keeps that level, and a batch that draws by its blocks keeps the level of each and the finest of them.
void Renderer3D::State::keepLevels(View& view) {
    for (const std::uint32_t slot : view.world->getLodGroups().getOrder()) {
        if (!view.groups[slot].hidden) {
            view.world->keepLodGroupLevel(slot, view.groups[slot].shown.level);
        }
    }

    const std::span<std::uint8_t> lodLevels = view.world->getLodLevels();
    for (const Draw& draw : view.draws) {
        if (draw.fade < 0 || draw.range.count > 0) {
            continue;
        }

        const auto level = static_cast<std::uint8_t>(draw.level);
        if (draw.copies == 1) {
            lodLevels[draw.place] = level;
            continue;
        }

        for (std::uint32_t member = draw.first; member < draw.first + draw.copies; ++member) {
            lodLevels[view.stream.runPlaces[member]] = level;
        }
    }

    for (const Draw& hidden : view.hiddenLevels) {
        lodLevels[hidden.place] = static_cast<std::uint8_t>(hidden.level);
    }

    for (const BatchRun& batch : view.shownBatches) {
        const std::span<const std::uint8_t> levels = std::span<const std::uint8_t>(view.shownLevels).subspan(batch.first, batch.count);
        view.world->keepBlockLevels(batch.place, levels);
        lodLevels[batch.place] = std::ranges::min(levels);
    }
}

// The draws of a run of instances that share a submesh, a mesh and a material, which the sort leaves next to each other, become one draw of every instance of the run, whose records a stream lays out one after another. Blended surfaces keep a draw for each instance, since they draw in the order of their distance, and so does a batched instance, which draws the copies of its batch, while casters draw depth alone, in any order. The instances of a run take the same decals, by the layers that the decals of the view ask for.
void Renderer3D::State::joinRuns(std::vector<Draw>& draws, Stream& stream, const RenderWorld3D::Instances& instances, bool casters, std::uint32_t receiverLayers, bool apart) const {
    std::size_t kept = 0;
    std::size_t index = 0;
    while (index < draws.size()) {
        Draw run = draws[index];
        const bool blended = (run.key >> 62U) >= static_cast<std::uint64_t>(Queue::Blend);
        std::size_t end = index + 1;
        if (!apart && (casters || !blended) && !instances.batches[run.place].batched) {
            while (end < draws.size() && sharesDraw(draws[end], run, instances, receiverLayers)) {
                ++end;
            }
        }

        if (end - index > 1) {
            run.copies = static_cast<std::uint32_t>(end - index);
            run.first = static_cast<std::uint32_t>(stream.runPlaces.size());
            for (std::size_t member = index; member < end; ++member) {
                stream.runPlaces.push_back(draws[member].place);
            }
        }

        if (run.shells > 0) {
            addShells(run, std::span(draws).subspan(index, end - index), stream, instances);
        }

        draws[kept] = run;
        ++kept;
        index = end;
    }

    draws.resize(kept);
    const gpu::Device::Capabilities& capabilities = device.getGpu().getCapabilities();
    if (!apart && deviceSupport.getTier() == Tier3D::Modern && capabilities.indirectBuffers && capabilities.indirectFirstInstance) {
        joinPools(draws, stream, instances, casters, receiverLayers);
    }
}

// The draws of the meshes of one pool that share a material lie next to each other too, and join as the records of one indirect draw, each with its range of the indices and its instances in the stream, where the draws of a single instance take a place as well.
void Renderer3D::State::joinPools(std::vector<Draw>& draws, Stream& stream, const RenderWorld3D::Instances& instances, bool casters, std::uint32_t receiverLayers) {
    std::size_t index = 0;
    while (index < draws.size()) {
        const std::size_t first = index;
        ++index;
        if (!isPooled(draws[first], instances, casters)) {
            continue;
        }

        while (index < draws.size() && isPooled(draws[index], instances, casters) && sharesPool(draws[index], draws[first], instances, receiverLayers)) {
            ++index;
        }

        if (index - first < 2) {
            continue;
        }

        for (std::size_t member = first; member < index; ++member) {
            Draw& draw = draws[member];
            if (draw.copies == 1) {
                draw.first = static_cast<std::uint32_t>(stream.runPlaces.size());
                stream.runPlaces.push_back(draw.place);
            }

            const Mesh3D& mesh = instances.meshes[draw.place];
            const IndexRange range = getIndexRange(mesh, mesh.getSubmeshes(draw.level)[draw.submesh]).value_or(IndexRange{});
            draw.arguments = static_cast<std::uint32_t>(stream.arguments.size());
            draw.follows = member != first;
            stream.arguments.push_back({.indexCount = range.count, .instanceCount = draw.copies, .firstIndex = range.first, .firstInstance = draw.first});
        }

        draws[first].joined = static_cast<std::uint32_t>(index - first);
    }
}

// A draw joins those of its pool when their order means nothing, it draws one copy of each instance and its mesh draws any index.
bool Renderer3D::State::isPooled(const Draw& draw, const RenderWorld3D::Instances& instances, bool casters) {
    const bool blended = (draw.key >> 62U) >= static_cast<std::uint64_t>(Queue::Blend);
    if ((blended && !casters) || draw.shells > 0 || instances.batches[draw.place].batched || instances.splats[draw.place]) {
        return false;
    }

    const Mesh3D& mesh = instances.meshes[draw.place];
    return mesh.getPoolId() != 0 && getIndexRange(mesh, mesh.getSubmeshes(draw.level)[draw.submesh]).has_value();
}

// The meshes of a pool hold the same attributes, so the draws of one material and one pass share their pipeline and their bindings, as long as they take the same decals.
bool Renderer3D::State::sharesPool(const Draw& draw, const Draw& first, const RenderWorld3D::Instances& instances, std::uint32_t receiverLayers) {
    const Mesh3D& mesh = instances.meshes[draw.place];
    const Mesh3D& firstMesh = instances.meshes[first.place];
    if (mesh.getPoolId() != firstMesh.getPoolId() || draw.pass != first.pass || draw.part != first.part || draw.fade != first.fade || draw.clips != first.clips || getDrawBits(draw, mesh) != getDrawBits(first, firstMesh)) {
        return false;
    }

    return draw.key >> 62U == first.key >> 62U && (draw.pass != 0 || getMaterialId(draw, instances) == getMaterialId(first, instances)) && getReceiver(instances, draw.place, receiverLayers) == getReceiver(instances, first.place, receiverLayers);
}

std::uint32_t Renderer3D::State::getMaterialId(const Draw& draw, const RenderWorld3D::Instances& instances) {
    const std::uint32_t slot = instances.meshes[draw.place].getSubmeshes(draw.level)[draw.submesh].material;
    return getMaterial(instances.materials[draw.place], slot).getId();
}

// The shells of a draw follow one another for each of its copies, from the skin outward, so a blended coat draws over its own skin. The shells spread evenly from 0 to 1.
void Renderer3D::State::addShells(Draw& draw, std::span<const Draw> members, Stream& stream, const RenderWorld3D::Instances& instances) {
    draw.firstShell = static_cast<std::uint32_t>(stream.shells.entries.size());
    const std::uint32_t last = std::max(draw.shells - 1, 1U);
    for (const Draw& member : members) {
        const RenderWorld3D::Batch& batch = instances.batches[member.place];
        const std::uint32_t first = batch.batched ? getFirstCopy(member, instances) : member.place;
        const std::uint32_t copies = batch.batched ? getDrawnCopies(member, instances) : 1U;
        for (std::uint32_t copy = first; copy < first + copies; ++copy) {
            const std::uint32_t record = member.range.listed ? stream.runPlaces[copy] : copy;
            for (std::uint32_t shell = 0; shell < draw.shells; ++shell) {
                stream.shells.places.push_back(member.place);
                stream.shells.entries.push_back((shell * kLastShell / last) << kShellPlaceBits | record);
            }
        }
    }
}

// The keys of two draws that share a run differ at most in the steps of distance of their low bits, which lie below the bit of the mirrored copies.
bool Renderer3D::State::sharesDraw(const Draw& draw, const Draw& run, const RenderWorld3D::Instances& instances, std::uint32_t receiverLayers) noexcept {
    if (draw.key / ShadowPlanner3D::kMirroredKey != run.key / ShadowPlanner3D::kMirroredKey) {
        return false;
    }

    if (getReceiver(instances, draw.place, receiverLayers) != getReceiver(instances, run.place, receiverLayers)) {
        return false;
    }

    if (draw.submesh != run.submesh || draw.level != run.level || instances.batches[draw.place].batched) {
        return false;
    }

    const Mesh3D& mesh = instances.meshes[draw.place];
    if (mesh.getId() != instances.meshes[run.place].getId()) {
        return false;
    }

    if (draw.pass != run.pass || draw.part != run.part || draw.fade != run.fade || draw.clips != run.clips) {
        return false;
    }

    return draw.pass != 0 || getMaterialId(draw, instances) == getMaterialId(run, instances);
}

// The layers by which an instance takes the decals and the lights of a view are its own among those that some decals or lights ask for, and every other one, so the instances that take the same ones share one value.
Renderer3D::State::Receiver Renderer3D::State::getReceiver(const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t receiverLayers) noexcept {
    return {.layers = instances.layers[place] | ~receiverLayers, .shadows = instances.receivesShadows[place] != 0};
}

// A view shows the decals whose boxes it can see within their distance, at most `kMaxViewDecals`: those that cover the most of it by the size of their box over their distance, in the order they lie over each other, and counts the others as cut. Every tile of a capture and every view of a group takes the same decals.
void Renderer3D::State::chooseDecals(View& view) const {
    const std::span<const RenderWorld3D::Decal> decals = view.picks ? std::span<const RenderWorld3D::Decal>{} : view.world->getDecals();
    view.decals.clear();
    view.decalsCut = 0;
    view.receiverLayers = 0;
    if (decals.empty()) {
        return;
    }

    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(view.planningViewProjection, depth.depthRange);
    const math::Vec3 eye = getSightCamera(view).position;
    for (std::uint32_t place = 0; place < decals.size(); ++place) {
        const RenderWorld3D::DecalOptions& decal = decals[place].options;
        const float distance = math::Vec3::distance(decal.position, eye);
        if (!decal.visible || decal.layers == 0 || decal.color.a == 0.0F || distance >= decal.maxDistance) {
            continue;
        }

        const float radius = decal.size.getLength() * 0.5F;
        if (frustum.classify(math::Sphere3D{.center = decal.position, .radius = radius}) == math::Frustum3D::Containment::Outside) {
            continue;
        }

        const float left = decal.maxDistance - distance;
        const float share = left < decal.fadeDistance ? left / decal.fadeDistance : 1.0F;
        view.decals.push_back({.place = place, .share = share, .cover = radius / std::max(distance, radius), .order = decal.order, .turn = decals[place].turn});
    }

    // clang-format off
    if (view.decals.size() > RenderWorld3D::kMaxViewDecals) {
        view.decalsCut = view.decals.size() - RenderWorld3D::kMaxViewDecals;
        std::ranges::nth_element(view.decals, view.decals.begin() + static_cast<std::ptrdiff_t>(RenderWorld3D::kMaxViewDecals), [](const DecalCandidate& lhs, const DecalCandidate& rhs) {
            return lhs.cover != rhs.cover ? lhs.cover > rhs.cover : lhs.turn > rhs.turn;
        });
        view.decals.resize(RenderWorld3D::kMaxViewDecals);
    }

    std::ranges::sort(view.decals, [](const DecalCandidate& lhs, const DecalCandidate& rhs) {
        return lhs.order != rhs.order ? lhs.order < rhs.order : lhs.turn < rhs.turn;
    });
    // clang-format on

    for (const DecalCandidate& candidate : view.decals) {
        const std::uint32_t layers = decals[candidate.place].options.layers;
        view.receiverLayers |= layers != kEveryLayer ? layers : 0U;
    }
}

// A view takes the boxes of one kind that it can see, at most `most`: those that cover the most of it, in the order they give their light. Returns the count of the others.
int Renderer3D::State::getBoxLevels(const lighting3d::LightProbeGrid3D& grid) const noexcept {
    return LightProbeGrids3D::getLevelCount(grid, device.getGpu().getCapabilities());
}

int Renderer3D::State::getBoxLevels(const lighting3d::ReflectionProbe3D&) const noexcept {
    return 1;
}

float Renderer3D::State::getBoxReach(const lighting3d::LightProbeGrid3D& grid, int level) noexcept {
    return grid.getReach(level);
}

float Renderer3D::State::getBoxReach(const lighting3d::ReflectionProbe3D& probe, int) noexcept {
    return probe.getReach();
}

template <typename Held, typename Options> std::size_t Renderer3D::State::chooseBoxes(View& view, std::span<const Held> held, Options Held::* options, std::size_t most, std::vector<BoxCandidate>& chosen) const {
    chosen.clear();
    if (held.empty() || view.picks || view.prepares) {
        return 0;
    }

    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(view.planningViewProjection, depth.depthRange);
    const math::Vec3 eye = getSightCamera(view).position;
    for (std::uint32_t place = 0; place < held.size(); ++place) {
        const Options& box = held[place].*options;
        if (!box.visible || box.layers == 0) {
            continue;
        }

        const float distance = math::Vec3::distance(box.position, eye);
        const int levels = getBoxLevels(box);
        for (int level = 0; level < levels; ++level) {
            const float radius = getBoxReach(box, level);
            if (frustum.classify(math::Sphere3D{.center = box.position, .radius = radius}) == math::Frustum3D::Containment::Outside) {
                continue;
            }

            const auto growth = static_cast<float>(1U << (3 * level));
            chosen.push_back({.place = place, .level = level, .cover = radius / std::max(distance, radius), .priority = box.priority, .volume = box.size.x * box.size.y * box.size.z * growth, .turn = held[place].turn});
        }
    }

    // clang-format off
    std::size_t cut = 0;
    if (chosen.size() > most) {
        cut = chosen.size() - most;
        std::ranges::nth_element(chosen, chosen.begin() + static_cast<std::ptrdiff_t>(most), [](const BoxCandidate& lhs, const BoxCandidate& rhs) {
            return lhs.cover != rhs.cover ? lhs.cover > rhs.cover : lhs.turn > rhs.turn;
        });
        chosen.resize(most);
    }

    std::ranges::sort(chosen, [](const BoxCandidate& lhs, const BoxCandidate& rhs) {
        if (lhs.priority != rhs.priority) {
            return lhs.priority > rhs.priority;
        }

        return lhs.volume != rhs.volume ? lhs.volume < rhs.volume : lhs.turn < rhs.turn;
    });
    // clang-format on

    for (const BoxCandidate& candidate : chosen) {
        const std::uint32_t layers = (held[candidate.place].*options).layers;
        view.receiverLayers |= layers != kEveryLayer ? layers : 0U;
    }

    return cut;
}

// The view of a face of a capture takes no reflection probe, so no probe mirrors the light of another one, while it takes the grids of light probes, whose light the surfaces of the capture throw back. The views that show no image take neither.
void Renderer3D::State::chooseProbes(View& view) const {
    const std::span<const RenderWorld3D::ReflectionProbe> probes = view.probeFace ? std::span<const RenderWorld3D::ReflectionProbe>() : view.world->getReflectionProbes();
    view.reflectionProbesCut = chooseBoxes(view, probes, &RenderWorld3D::ReflectionProbe::probe, RenderWorld3D::kMaxViewReflectionProbes, view.reflectionProbes);
    view.lightProbeGridsCut = chooseBoxes(view, view.world->getLightProbeGrids(), &RenderWorld3D::LightProbeGrid::grid, RenderWorld3D::kMaxViewLightProbeGrids, view.lightProbeGrids);
}

// A view shows the volumes of fog that its camera sees, at most as many as its tier holds: those that cover the most of it.
void Renderer3D::State::chooseFogVolumes(View& view) const {
    view.fogVolumes.clear();
    view.fogVolumesCut = 0;
    const std::span<const RenderWorld3D::FogVolume> held = view.world->getFogVolumes();
    if (held.empty() || !view.seesAir || view.prepares) {
        return;
    }

    const Camera3D& camera = getSightCamera(view);
    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(view.planningViewProjection, depth.depthRange);
    for (std::uint32_t place = 0; place < held.size(); ++place) {
        const lighting3d::FogVolume3D& volume = held[place].volume;
        const float radius = volume.getReach();
        const bool shows = volume.visible && volume.density > 0.0F && (volume.layers & camera.layers) != 0;
        if (!shows || frustum.classify(math::Sphere3D{.center = volume.position, .radius = radius}) == math::Frustum3D::Containment::Outside) {
            continue;
        }

        const float distance = math::Vec3::distance(volume.position, camera.position);
        view.fogVolumes.push_back({.place = place, .cover = radius / std::max(distance, radius), .turn = held[place].turn});
    }

    const std::size_t most = deviceSupport.getTier() == Tier3D::Modern ? RenderWorld3D::kMaxViewFogVolumes : RenderWorld3D::kMaxPortableViewFogVolumes;
    if (view.fogVolumes.size() <= most) {
        return;
    }

    // clang-format off
    view.fogVolumesCut = view.fogVolumes.size() - most;
    std::ranges::nth_element(view.fogVolumes, view.fogVolumes.begin() + static_cast<std::ptrdiff_t>(most), [](const BoxCandidate& lhs, const BoxCandidate& rhs) {
        return lhs.cover != rhs.cover ? lhs.cover > rhs.cover : lhs.turn > rhs.turn;
    });
    view.fogVolumes.resize(most);
    std::ranges::sort(view.fogVolumes, {}, &BoxCandidate::turn);
    // clang-format on
}

// The box of a probe or a grid as `haylen_place_box` of the shader library reads it: the rows that take a point of the world into the box, in meters from its middle, and half the size of the box with 1 over its blend distance.
Renderer3D::State::LightRecord Renderer3D::State::makeBoxRecord(math::Vec3 position, const math::Quat& rotation, math::Vec3 size, float blendDistance) noexcept {
    // clang-format off
    const auto makeRow = [&](math::Vec3 axis) {
        const math::Vec3 turned = rotation.rotate(axis);
        return std::array<float, 4>{turned.x, turned.y, turned.z, -math::Vec3::dot(turned, position)};
    };
    // clang-format on

    // A box without a blend distance ends within a millimeter of its faces, so a floor that lies on one keeps its whole share.
    constexpr float kLeastBlend = 1e-3F;
    return {
        .position = makeRow({1.0F, 0.0F, 0.0F}),
        .direction = makeRow({0.0F, 1.0F, 0.0F}),
        .color = makeRow({0.0F, 0.0F, 1.0F}),
        .extra = {size.x * 0.5F, size.y * 0.5F, size.z * 0.5F, 1.0F / std::max(blendDistance, kLeastBlend)},
    };
}

// The records of a reflection probe as `haylen_read_probe` of the shader library reads them: its box, the place of its light, the place of its capture in the box with its intensity, and its levels and its layers.
void Renderer3D::State::writeReflectionProbe(const lighting3d::ReflectionProbe3D& probe, const ReflectionProbes3D::Light& light, std::span<LightRecord, kReflectionProbeRecords> records) noexcept {
    records[0] = makeBoxRecord(probe.position, probe.rotation, probe.size, probe.blendDistance);
    records[1].position = {static_cast<float>(light.x), static_cast<float>(light.y), static_cast<float>(light.side), static_cast<float>(light.layer)};
    records[1].direction = {probe.captureOffset.x, probe.captureOffset.y, probe.captureOffset.z, probe.intensity};
    records[1].color = {static_cast<float>(light.levels - 1), probe.boxProjection ? 1.0F : 0.0F, static_cast<float>(probe.layers & 0xFFFFU), static_cast<float>(probe.layers >> 16U)};
}

// The records of a grid of light probes as `haylen_read_grid` of the shader library reads them: its box, the place of its light with the heights that stand over each other there, the counts of its probes, which are 0 for a grid that is dark, with its normal bias, its intensity, whether it fades over its last cells and its layers, and the place of the maps of what its probes see, whose count in a row is 0 for a grid without them.
void Renderer3D::State::writeLightProbeGrid(const lighting3d::LightProbeGrid3D& grid, const LightProbeGrids3D::Light& light, std::span<LightRecord, kLightProbeGridRecords> records) noexcept {
    records[0] = makeBoxRecord(light.position, light.rotation, light.size, grid.blendDistance);
    records[1].position = {static_cast<float>(light.x), static_cast<float>(light.y), static_cast<float>(light.rows), static_cast<float>(light.layer)};
    records[1].direction = {static_cast<float>(light.counts[0]), static_cast<float>(light.counts[1]), static_cast<float>(light.counts[2]), grid.normalBias};
    records[1].color = {grid.intensity, light.fadesInside ? 1.0F : 0.0F, static_cast<float>(grid.layers & 0xFFFFU), static_cast<float>(grid.layers >> 16U)};
    records[1].extra = {static_cast<float>(light.maps[0]), static_cast<float>(light.maps[1]), static_cast<float>(light.maps[2]), static_cast<float>(light.maps[3])};
}

// The probes and the grids of a view take their places on the frame thread, once the view chose them. The records of one without light yet hold no layer, so no surface takes it.
void Renderer3D::State::requestProbes(View& view) {
    std::size_t record = view.lightCandidates.size() - view.lightsCut + view.decals.size() * kDecalRecords;
    for (const BoxCandidate& candidate : view.reflectionProbes) {
        const RenderWorld3D::ReflectionProbe& reflection = view.world->getReflectionProbes()[candidate.place];
        if (const std::optional<ReflectionProbes3D::Light> light = reflectionProbes.request(view.world, reflection)) {
            writeReflectionProbe(reflection.probe, *light, std::span(view.lightRecords).subspan(record).first<kReflectionProbeRecords>());
            view.digest = fold(view.digest, light->revision);
        }

        record += kReflectionProbeRecords;
    }

    std::size_t captured = 0;
    for (const BoxCandidate& candidate : view.lightProbeGrids) {
        const RenderWorld3D::LightProbeGrid& held = view.world->getLightProbeGrids()[candidate.place];
        if (const std::optional<LightProbeGrids3D::Light> light = lightProbeGrids.request(view.world, held, candidate.level, view.probeFace.has_value())) {
            writeLightProbeGrid(held.grid, *light, std::span(view.lightRecords).subspan(record).first<kLightProbeGridRecords>());
            view.digest = fold(view.digest, light->revision);
        }

        const bool asksForRays = held.grid.update == lighting3d::LightProbeGrid3D::Update::Live && !held.grid.probes;
        view.seesLiveProbes = view.seesLiveProbes || (!view.probeFace && lightProbeGrids.isFollowing(*view.world, held));
        captured += asksForRays && !view.probeFace && candidate.level == 0 ? 1U : 0U;
        record += kLightProbeGridRecords;
    }

    const bool lights = EnvironmentBaker3D::canBake(device.getGpu().getCapabilities());
    degradations.add(Degradation3D::Kind::ReflectionProbes, lights ? 0 : view.reflectionProbes.size(), deviceSupport.getReason(Degradation3D::Kind::ReflectionProbes));
    degradations.add(Degradation3D::Kind::LightProbeGrids, lights ? 0 : view.lightProbeGrids.size(), deviceSupport.getReason(Degradation3D::Kind::LightProbeGrids));
    degradations.add(Degradation3D::Kind::LightProbeGridRays, LightProbeGrids3D::canFollow(device.getGpu().getCapabilities()) ? 0 : captured, deviceSupport.getReason(Degradation3D::Kind::LightProbeGridRays), core::Log::Level::Info);
}

// The records of a decal as `haylen_apply_decal` of the shader library reads them: the rows that take a point of the world into its box, its color with its share, its emission with the scale of its normals, its region, the cosine of its largest angle with the scale of its fade and its layers, and its metallic share and roughness, below 0 for what the surface keeps, before the layers of its textures, which follow once the array gave them.
void Renderer3D::State::writeDecal(const RenderWorld3D::DecalOptions& decal, float share, std::span<LightRecord, kDecalRecords> records) noexcept {
    // clang-format off
    const auto makeRow = [&decal](math::Vec3 axis, float side) {
        const math::Vec3 scaled = decal.rotation.rotate(axis) / side;
        return std::array<float, 4>{scaled.x, scaled.y, scaled.z, -math::Vec3::dot(scaled, decal.position)};
    };
    // clang-format on
    const math::Color color = decal.color.getLinear();
    const math::Color emission = decal.emissiveColor.getLinear();
    records[0].position = makeRow({1.0F, 0.0F, 0.0F}, decal.size.x);
    records[0].direction = makeRow({0.0F, 1.0F, 0.0F}, decal.size.y);
    records[0].color = makeRow({0.0F, 0.0F, 1.0F}, decal.size.z);
    records[0].extra = {color.r, color.g, color.b, decal.color.a * share};

    // A decal without a fade ends within a small part of a degree, since the steps of the fade divide by its width.
    constexpr float kLeastFade = 1e-4F;
    const float last = std::cos(decal.maxAngle);
    const float fade = std::max(std::cos(decal.maxAngle - decal.fadeAngle) - last, kLeastFade);
    const float unset = decal.ormTexture.isValid() ? 1.0F : -1.0F;
    records[1].position = {emission.r * decal.emissiveStrength, emission.g * decal.emissiveStrength, emission.b * decal.emissiveStrength, decal.normalScale};
    records[1].direction = {decal.region.x, decal.region.y, decal.region.width, decal.region.height};
    records[1].color = {last, 1.0F / fade, static_cast<float>(decal.layers & 0xFFFFU), static_cast<float>(decal.layers >> 16U)};
    records[1].extra = {decal.metallic.value_or(unset), decal.roughness.value_or(unset), 0.0F, 0.0F};
}

// The decals of a view take the layers of their textures on the frame thread, once the view chose them.
void Renderer3D::State::requestDecalLayers(View& view) {
    const std::size_t taken = view.lightCandidates.size() - view.lightsCut;
    for (std::size_t index = 0; index < view.decals.size(); ++index) {
        const RenderWorld3D::DecalOptions& decal = view.world->getDecals()[view.decals[index].place].options;
        const DecalAtlas3D::Layers layers = decalAtlas.request(decal, frame);
        std::array<float, 4>& packed = view.lightRecords[taken + index * kDecalRecords + 1].extra;
        packed[2] = static_cast<float>(layers.baseColor + 256 * layers.normal);
        packed[3] = static_cast<float>(layers.orm + 256 * layers.emissive + (decal.coversColor ? 0 : 65536));
    }
}

// The lights of a view take the layers of their cookies as its decals take those of their textures.
void Renderer3D::State::requestCookieLayers(View& view) {
    const std::size_t taken = view.lightCandidates.size() - view.lightsCut;
    for (std::size_t index = 0; index < taken; ++index) {
        const std::uint32_t place = view.lightCandidates[index].place;
        const std::optional<LightPicture> picture = findLightPicture(view, place);
        const graphics::Texture& cookie = picture ? picture->texture : getLights(view)[place].cookie;
        if (cookie.isValid()) {
            const std::size_t details = static_cast<std::size_t>(view.lightRecords[index].direction[3]) / kDetailStep;
            view.lightRecords[details].position[3] += static_cast<float>(decalAtlas.requestCookie(cookie, frame));
        }
    }
}

// A light that comes in almost along the water would stretch the picture without end.
const RenderWorld3D::Caustics* Renderer3D::State::findCaustics(const RenderWorld3D& world, const lighting3d::Light3D& light) noexcept {
    constexpr float kLowest = -0.1F;
    const std::optional<RenderWorld3D::Caustics>& caustics = world.getCaustics();
    const bool shines = light.type == lighting3d::Light3D::Type::Directional && light.direction.y < kLowest && !light.cookie.isValid();
    return caustics && shines ? &*caustics : nullptr;
}

std::optional<Renderer3D::State::LightPicture> Renderer3D::State::findLightPicture(const View& view, std::uint32_t place) {
    const std::array<const SkyBodies3D::Body*, 2> bodies{&view.sight.bodies.sun, &view.sight.bodies.moon};
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        const CloudLayers3D::Shadow& shadow = view.cloudShadows[index];
        if (shadow.strength > 0.0F && bodies[index]->place == place) {
            return LightPicture{.texture = shadow.picture, .area = shadow.area, .level = shadow.level, .offset = shadow.offset, .numbers = {shadow.level, 1.0F, 1.0F / CloudLayers3D::kPassage, shadow.strength}};
        }
    }

    if (const RenderWorld3D::Caustics* caustics = findCaustics(*view.world, getLights(view)[place])) {
        return LightPicture{.texture = caustics->picture, .area = caustics->area, .level = caustics->level, .offset = caustics->offset, .numbers = {caustics->start, caustics->scale, 1.0F / caustics->focus, 0.0F}};
    }

    return std::nullopt;
}

// The rows of a cookie turn a point of the world around the light into its picture: across it and down it as the light sees it, and along the direction of the light. The rows of a spot light reach 0.5 at the edge of its cone one meter along it, and those of a directional light count the tiles, whose record keeps the last row for the numbers of a picture that is no cookie.
std::optional<Renderer3D::State::LightRecord> Renderer3D::State::getLightDetails(const lighting3d::Light3D& light, const std::optional<LightPicture>& picture) noexcept {
    const bool shaped = light.cookie.isValid() || picture;
    if (light.specular == 1.0F && light.fogIntensity == 1.0F && light.layers == kEveryLayer && light.shadowMask == lighting3d::Light3D::ShadowMask::None && !shaped) {
        return std::nullopt;
    }

    const float fogged = std::round(light.fogIntensity * kFogIntensitySteps) * kCookieLayers;
    const std::uint32_t lower = (light.layers & 0xFFFFU) + (static_cast<std::uint32_t>(light.shadowMask) << 16U);
    LightRecord details{.position = {light.specular, static_cast<float>(lower), static_cast<float>(light.layers >> 16U), fogged}};
    if (!shaped) {
        return details;
    }

    // The point follows its ray back to the still water or up to the clouds, whose picture lies along the axes of the world.
    if (picture) {
        const math::Vec3 lean = light.direction / light.direction.y;
        const float scale = 1.0F / picture->area;
        details.direction = {scale, -lean.x * scale, 0.0F, lean.x * picture->level * scale + picture->offset.x};
        details.color = {0.0F, -lean.z * scale, scale, lean.z * picture->level * scale + picture->offset.y};
        details.extra = picture->numbers;
        return details;
    }

    // clang-format off
    const auto makeRow = [&light](math::Vec3 axis, float scale) {
        const math::Vec3 scaled = axis * scale;
        return std::array<float, 4>{scaled.x, scaled.y, scaled.z, -math::Vec3::dot(scaled, light.position)};
    };
    // clang-format on

    // A cone as wide as half of space has no edge on a flat picture, so the picture of so wide a cone ends within a small part of a degree of it.
    constexpr float kWidestCookie = 1.56F;
    math::Vec2 scale{1.0F, 1.0F};
    if (light.type == lighting3d::Light3D::Type::Spot) {
        scale.x = 0.5F / std::tan(std::min(light.outerConeAngle, kWidestCookie));
        scale.y = scale.x;
    } else if (light.type == lighting3d::Light3D::Type::Directional) {
        scale = {1.0F / light.size.x, 1.0F / light.size.y};
    }

    details.direction = makeRow(light.widthAxis, scale.x);
    details.color = makeRow(math::Vec3::cross(light.direction, light.widthAxis), scale.y);
    details.extra = light.type == lighting3d::Light3D::Type::Directional ? std::array<float, 4>{} : makeRow(light.direction, 1.0F);
    return details;
}

// A view takes the lights that can reach what it sees, at most the light budget and the lights of the quality: the lights without a position first, then those that shine strongest at the camera, by their intensity over the square of their distance from it, and counts the others as cut. Every tile of a capture takes the lights that reach its whole image, so all of them cut the same lights.
void Renderer3D::State::chooseLights(View& view) const {
    const std::span<const lighting3d::Light3D> lights = view.picks ? std::span<const lighting3d::Light3D>{} : getLights(view);
    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(view.planningViewProjection, depth.depthRange);
    const math::Vec3 eye = getSightCamera(view).position;
    view.lightCandidates.clear();

    for (std::uint32_t place = 0; place < lights.size(); ++place) {
        const lighting3d::Light3D& light = lights[place];
        if (!light.visible || light.layers == 0) {
            continue;
        }

        const bool positional = light.isPositional();
        if (positional && frustum.classify(math::Sphere3D{.center = light.position, .radius = light.range}) == math::Frustum3D::Containment::Outside) {
            continue;
        }

        const float eyeDistanceSquared = math::Vec3::distanceSquared(light.position, eye);
        const float share = light.getDistanceShare(std::sqrt(eyeDistanceSquared));
        if (share == 0.0F) {
            continue;
        }

        // An area light shines about as strongly as a point light of its luminance times its area, and a light that takes light away changes the view as much as one that gives as much.
        const float distanceSquared = positional ? std::max(eyeDistanceSquared, 1.0F) : 1.0F;
        const float area = light.isArea() ? light.getArea() : 1.0F;
        const float strength = std::abs(light.getStandardIntensity()) * share * area * light.color.getLuminance() / distanceSquared;
        view.lightCandidates.push_back({.positional = positional, .strength = strength, .share = share, .place = place});
    }

    const std::size_t taken = std::min<std::size_t>(view.lightCandidates.size(), quality.lights.value_or(lightBudget));
    view.lightsCut = view.lightCandidates.size() - taken;

    // clang-format off
    std::ranges::partial_sort(view.lightCandidates, view.lightCandidates.begin() + static_cast<std::ptrdiff_t>(taken), [](const LightCandidate& lhs, const LightCandidate& rhs) {
        if (lhs.positional != rhs.positional) {
            return !lhs.positional;
        }

        return lhs.strength != rhs.strength ? lhs.strength > rhs.strength : lhs.place < rhs.place;
    });
    // clang-format on

    for (std::size_t index = 0; index < taken; ++index) {
        const std::uint32_t layers = lights[view.lightCandidates[index].place].layers;
        view.receiverLayers |= layers != kEveryLayer ? layers : 0U;
    }

    writeLights(view, taken);
    planShadows(view, taken);
    assignContactShadows(view, taken);
    assignScreenShadows(view, taken);
}

// The lights block of a view holds the lights it took from its eye: the lights without a position come first, and the clusters of the view list those with one. The records of its decals, of its reflection probes and then of its grids of light probes, which take theirs once those gave them their light, follow those of its lights, and after them come the details of the lights that have any.
void Renderer3D::State::writeLights(View& view, std::size_t taken) const {
    const std::span<const lighting3d::Light3D> lights = getLights(view);
    const math::Vec3 eye = view.camera.position;
    const auto globals = static_cast<std::size_t>(std::ranges::count_if(view.lightCandidates.begin(), view.lightCandidates.begin() + static_cast<std::ptrdiff_t>(taken), [](const LightCandidate& candidate) { return !candidate.positional; }));
    LightsBlock& block = view.lights;
    block.eye = {eye.x, eye.y, eye.z, view.exposure};
    block.counts = {static_cast<float>(globals), static_cast<float>(taken - globals), view.compresses ? 1.0F : 0.0F, view.unsignedLight ? 1.0F : 0.0F};

    view.lightRecords.assign(taken + view.decals.size() * kDecalRecords + view.reflectionProbes.size() * kReflectionProbeRecords + view.lightProbeGrids.size() * kLightProbeGridRecords, {});
    for (std::size_t index = 0; index < taken; ++index) {
        const LightCandidate& candidate = view.lightCandidates[index];
        const lighting3d::Light3D& light = lights[candidate.place];
        const math::Color color = light.getLinearColor();
        const float intensity = light.getStandardIntensity() * candidate.share;
        LightRecord& record = view.lightRecords[index];
        record.position = {light.position.x, light.position.y, light.position.z, light.range};
        record.direction = {light.direction.x, light.direction.y, light.direction.z, static_cast<float>(light.type)};
        record.color = {color.r * intensity, color.g * intensity, color.b * intensity, light.shadowIntensity};
        record.extra = getLightExtra(*view.world, light);
    }

    for (std::size_t index = 0; index < view.decals.size(); ++index) {
        const DecalCandidate& candidate = view.decals[index];
        writeDecal(view.world->getDecals()[candidate.place].options, candidate.share, std::span(view.lightRecords).subspan(taken + index * kDecalRecords).first<kDecalRecords>());
    }

    for (std::size_t index = 0; index < taken; ++index) {
        const lighting3d::Light3D& light = lights[view.lightCandidates[index].place];
        if (const std::optional<LightRecord> details = getLightDetails(light, findLightPicture(view, view.lightCandidates[index].place))) {
            view.lightRecords[index].direction[3] += static_cast<float>(kDetailStep * view.lightRecords.size());
            view.lightRecords.push_back(*details);
        }
    }

    const bool occludes = (static_cast<std::uint8_t>(view.outputs.occlusion) & static_cast<std::uint8_t>(gpu::Device::ColorMask::Red)) != 0;
    block.screen = {occludes ? 1.0F : 0.0F, static_cast<float>(view.decals.size()), static_cast<float>(view.lightProbeGrids.size()), static_cast<float>(view.number)};
    block.environment = {};
    block.environmentTurn = getSkyTurn(math::Quat::identity());
    block.irradiance = {};
    if (view.environment) {
        const EnvironmentBaker3D::Bake& bake = *view.environment;
        block.environment = {bake.reflectionIntensity, static_cast<float>(bake.levels - 1), bake.ambient ? 1.0F : 0.0F, 0.0F};
        block.environmentTurn = getSkyTurn(view.environmentRotation);
        block.irradiance = EnvironmentBaker3D::turnIrradiance(bake.irradiance, view.environmentRotation);
    }

    block.environment[3] = static_cast<float>(view.reflectionProbes.size());
    writeFog(view, globals);
    writeAir(view);
    buildClusters(view, globals, taken);
}

// The fog of a view and its volumes glow around the strongest directional light that the view takes, which its candidates hold first.
void Renderer3D::State::writeFog(View& view, std::size_t globals) const {
    LightsBlock& block = view.lights;
    block.fogLight = {};
    block.fogNumbers = {};
    block.fogLimits = {};
    block.fogSun = {};
    block.fogSunLight = {};
    block.fogGrid = {};
    block.fogGridSize = {};
    block.start = {};
    if (const std::optional<math::Plane3D>& plane = view.camera.obliquePlane) {
        block.start = {plane->normal.x, plane->normal.y, plane->normal.z, plane->distance};
    }

    writeFogVolumes(view);
    if (view.fog) {
        writeFogOptions(view);
    }

    const float scattering = view.fog ? view.fog->getOptions().scattering : 0.0F;
    if (scattering == 0.0F && view.fogVolumes.empty()) {
        return;
    }

    const std::span<const lighting3d::Light3D> lights = getLights(view);
    const auto candidates = std::span(view.lightCandidates).first(globals);
    // clang-format off
    const auto sun = std::ranges::find_if(candidates, [lights](const LightCandidate& candidate) { return lights[candidate.place].type == lighting3d::Light3D::Type::Directional; });
    // clang-format on
    if (sun == candidates.end()) {
        return;
    }

    const lighting3d::Light3D& light = lights[sun->place];
    const math::Color lit = light.getLinearColor();
    const float intensity = light.getStandardIntensity() * sun->share * light.fogIntensity;
    block.fogSun = {-light.direction.x, -light.direction.y, -light.direction.z, block.fogSun[3]};
    block.fogSunLight = {lit.r * intensity * scattering, lit.g * intensity * scattering, lit.b * intensity * scattering, scattering};
    block.fogVolumeSun = {lit.r * intensity, lit.g * intensity, lit.b * intensity, block.fogVolumeSun[3]};
}

void Renderer3D::State::writeFogOptions(View& view) {
    LightsBlock& block = view.lights;
    const lighting3d::Fog3D::Options& options = view.fog->getOptions();
    const bool linear = options.falloff == lighting3d::Fog3D::Falloff::Linear;
    const math::Color color = options.color.getLinear();
    const auto height = static_cast<float>(static_cast<double>(options.height) - view.world->getOrigin().y);
    block.fogLight = {color.r * options.intensity, color.g * options.intensity, color.b * options.intensity, static_cast<float>(options.falloff) + 1.0F};
    block.fogNumbers = {options.density, height, options.heightFalloff, options.startDistance};
    block.fogLimits = {options.maxOpacity, options.backgroundOpacity, linear ? 1.0F / (options.endDistance - options.startDistance) : 0.0F, block.environment[2] > 0.5F ? options.environment : 0.0F};
    block.fogSun[3] = options.anisotropy;
    block.fogSunLight[3] = options.scattering;
    block.fogVolumeNumbers[0] = options.volumetric ? 1.0F : 0.0F;
}

void Renderer3D::State::writeFogVolumes(View& view) {
    LightsBlock& block = view.lights;
    block.fogVolumeSun = {0.0F, 0.0F, 0.0F, static_cast<float>(view.fogVolumes.size())};
    block.fogVolumeNumbers = {};
    block.fogVolumes = {};
    const bool surrounded = block.environment[2] > 0.5F;
    for (std::size_t index = 0; index < view.fogVolumes.size(); ++index) {
        block.fogVolumes[index] = makeFogVolumeRecord(view.world->getFogVolumes()[view.fogVolumes[index].place].volume, surrounded, view.world->getTime());
    }
}

Renderer3D::State::FogVolumeRecord Renderer3D::State::makeFogVolumeRecord(const lighting3d::FogVolume3D& volume, bool surrounded, double time) noexcept {
    const math::Vec3 half = volume.size * 0.5F;
    const std::array<float, 3> sides{half.x, half.y, half.z};
    const std::array<math::Vec3, 3> axes{volume.rotation.rotate({1.0F, 0.0F, 0.0F}), volume.rotation.rotate({0.0F, 1.0F, 0.0F}), volume.rotation.rotate({0.0F, 0.0F, 1.0F})};
    const bool rounded = volume.shape == lighting3d::FogVolume3D::Shape::Ellipsoid;
    const float cells = 1.0F / volume.noiseSize;
    const math::Color own = volume.color.getLinear();
    const math::Color tint = volume.tint.getLinear();

    // A volume without a fade ends within a small share of its size, so its fade divides by no 0.
    constexpr float kLeastFade = 1e-4F;
    FogVolumeRecord record{
        .numbers = {volume.density, volume.anisotropy, rounded ? 1.0F : 0.0F, cells},
        .light = {own.r * volume.intensity, own.g * volume.intensity, own.b * volume.intensity, surrounded ? volume.environment : 0.0F},
        .fade = {0.0F, 0.0F, 0.0F, volume.noise},
        .scattering = {tint.r * volume.scattering, tint.g * volume.scattering, tint.b * volume.scattering, 0.0F},
    };
    for (std::size_t axis = 0; axis < axes.size(); ++axis) {
        const math::Vec3 row = axes[axis] / sides[axis];
        record.rows[axis] = {row.x, row.y, row.z, -math::Vec3::dot(row, volume.position)};
        record.fade[axis] = std::clamp(volume.fadeDistance / sides[axis], kLeastFade, 1.0F);

        // The noise repeats after 256 cells, so its place wraps there and keeps its digits in a world that runs for days.
        constexpr double kPeriod = 256.0;
        const double moved = static_cast<double>(math::Vec3::dot(axes[axis], volume.noiseVelocity) * cells) * time;
        record.noise[axis] = static_cast<float>(-std::fmod(moved, kPeriod));
    }

    // The share of the light of an ellipsoid follows the square of the distance from its middle, whose fade starts as deep as that of its shortest axis.
    if (rounded) {
        const float depth = std::clamp(volume.fadeDistance / std::min({half.x, half.y, half.z}), kLeastFade, 1.0F);
        const float whole = 1.0F - (1.0F - depth) * (1.0F - depth);
        record.fade = {whole, whole, whole, volume.noise};
    }

    return record;
}

// The air of an atmosphere lies over the surfaces of a view as it lies in its sky: the light of the sun and the moon that arrives at the eye, whether or not it dims their light on the surfaces, and the light that the air scattered before, whose mean over every direction the bake of the environment holds.
void Renderer3D::State::writeAir(View& view) {
    LightsBlock& block = view.lights;
    block.airGas = {};
    block.airHaze = {};
    block.airHazeExtinction = {};
    block.airScattered = {};
    block.airToward = {};
    block.airLight = {};
    const std::optional<lighting3d::Environment3D>& environment = getEnvironment(view);
    if (!view.seesAir || !environment) {
        return;
    }

    const lighting3d::Environment3D::Options& options = environment->getOptions();
    if (options.sky != lighting3d::Environment3D::Sky::Atmosphere || !options.atmosphere.aerialPerspective) {
        return;
    }

    const AirOptics3D optics(options.atmosphere);
    const AirOptics3D::Numbers& numbers = optics.getNumbers();
    block.airGas = numbers[0];
    block.airHaze = numbers[1];
    block.airHazeExtinction = numbers[2];
    const math::Vec3 around = view.environment ? view.environment->meanLight : math::Vec3{};
    block.airScattered = {around.x, around.y, around.z, static_cast<float>(options.atmosphere.seaLevel - view.world->getOrigin().y)};
    const std::array<const SkyBodies3D::Body*, 2> bodies{&view.sight.bodies.sun, &view.sight.bodies.moon};
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        const SkyBodies3D::Body& body = *bodies[index];
        const math::Vec3 light = body.getShine() * optics.getArriving(view.sight.height, body) * options.intensity;
        block.airToward[index] = {body.toward.x, body.toward.y, body.toward.z, 0.0F};
        block.airLight[index] = {light.x, light.y, light.z, 0.0F};
    }
}

// A volumetric fog and the volumes of fog of a view gather in a grid of the view the light that they scatter and that of the light probes in sight, and any other fog is a function of the ray alone. The volumes of a view without a volumetric fog reach as far in the grid as the farthest of them, at most as far as such a fog does by default. The second eye of a pair that draws in one pass of two views reads the grid of the first, and the picks, the debug views, the views that ready materials, the faces of the reflection probes and the views whose image the world reads take the function. A view that already shows the fog without its grid keeps it until the programs of the grid compiled, and one that starts waits for them.
void Renderer3D::State::planFog(View& view) {
    view.gathersFog = false;
    view.awaitsFog = false;
    const lighting3d::Fog3D::Options fog = view.fog ? view.fog->getOptions() : lighting3d::Fog3D::Options{};
    const bool volumetric = fog.volumetric && (fog.scattering > 0.0F || (fog.environment > 0.0F && !view.lightProbeGrids.empty()));
    // clang-format off
    const bool probed = !view.lightProbeGrids.empty();
    const bool clouded = std::ranges::any_of(view.fogVolumes, [&view, probed](const BoxCandidate& candidate) {
        const lighting3d::FogVolume3D& volume = view.world->getFogVolumes()[candidate.place].volume;
        return volume.scattering > 0.0F || (volume.environment > 0.0F && probed);
    });
    // clang-format on
    const bool gathers = volumetric || clouded;
    const bool asked = gathers && !view.picks && view.debugView == DebugView3D::None && !view.prepares && !view.probeFace && !view.feedsWorld && view.eyeLayer != 1;
    const bool runs = !asked || deviceSupport.getSupport(Degradation3D::Kind::VolumetricFog).state == ViewEffect3D::Support::State::Supported;
    degradations.add(Degradation3D::Kind::VolumetricFog, !runs && volumetric ? 1 : 0, deviceSupport.getReason(Degradation3D::Kind::VolumetricFog), core::Log::Level::Info);
    degradations.add(Degradation3D::Kind::FogVolumes, !runs && clouded ? view.fogVolumes.size() : 0, deviceSupport.getReason(Degradation3D::Kind::FogVolumes), core::Log::Level::Info);
    degradations.add(Degradation3D::Kind::FogVolumesCut, view.fogVolumesCut, "A 3D view shows a bounded number of volumes of fog, those that cover the most of it, so the others do not show. Join small volumes that lie close together into larger ones.");
    if (!asked || !runs) {
        view.fogGrid = {};
        return;
    }

    if (!fogPrograms) {
        fogPrograms.emplace(device, shaders);
    }

    if (!fogPrograms->isReady(device, views[view.leader].shadows.hasTiles())) {
        view.awaitsFog = !view.continues;
        view.fogGrid.forget();
        return;
    }

    const bool paired = view.eyeLayer == 0;
    const View& second = paired ? views[*view.partner] : view;
    const std::array<FogGrid3D::Eye, 2> eyes{makeFogEye(view), makeFogEye(second)};
    const math::Mat4 clusters = paired ? view.groupProjection * view.group.getViewMatrix() : view.steadyProjection * view.viewMatrix;
    const FogGrid3D::Frame planned{
        .eyes = std::span(eyes).first(paired ? 2 : 1),
        .width = view.width,
        .height = view.height,
        .scale = view.scale,
        .left = view.tile.x,
        .top = view.tile.y,
        .reach = volumetric ? fog.volumetricDistance : getFogVolumesReach(view),
        .quality = quality.fog,
        .clusters = clusters,
        .jitters = view.jittered,
        .continues = view.continues,
        .number = view.slotFrame,
        .exposure = view.exposure,
    };
    const FogGrid3D::Place place = view.fogGrid.plan(device, planned);
    view.lights.fogGrid = place.grid;
    view.lights.fogGridSize = place.size;
    view.gathersFog = true;
    stats.uploadedBytes += planned.eyes.size() * FogGrid3D::kEyeBlockSize;
}

float Renderer3D::State::getFogVolumesReach(const View& view) {
    constexpr float kNearest = 1.0F;
    float reach = kNearest;
    for (const BoxCandidate& candidate : view.fogVolumes) {
        const lighting3d::FogVolume3D& volume = view.world->getFogVolumes()[candidate.place].volume;
        reach = std::max(reach, math::Vec3::distance(volume.position, view.camera.position) + volume.getReach());
    }

    return std::min(reach, lighting3d::Fog3D::Options{}.volumetricDistance);
}

FogGrid3D::Eye Renderer3D::State::makeFogEye(const View& view) noexcept {
    return {.viewMatrix = view.viewMatrix, .projection = view.steadyProjection, .previousViewMatrix = view.previousViewMatrix, .previousProjection = view.previousSteadyProjection};
}

// The lights of the fog shine through the shadows of the view that leads the group.
void Renderer3D::State::fillFog(const View& view) {
    const View& leader = views[view.leader];
    const gpu::Device::Image cookies = decalAtlas.getImage();
    view.fogGrid.fill(device, composer, *fogPrograms,
                      {
                          .lights = view.lightsBuffer.getGpuBuffer(),
                          .shadows = leader.shadowsBuffer.getGpuBuffer(),
                          .records = view.lightRecordsBuffer.getGpuBuffer(),
                          .clusters = view.clusterBuffer.getGpuBuffer(),
                          .atlas = shadowAtlas.isValid() ? shadowAtlas.getResource()->getImage() : gpu::Device::Image{},
                          .atlasSampler = shadowSampler.get(),
                          .layers = lightLayers.getImage(),
                          .cookies = cookies.isValid() ? cookies : device.getWhiteTexture(gpu::Device::TextureType::Array).getResource()->getImage(),
                          .linearSampler = linearSampler,
                          .shadowed = leader.shadows.hasTiles(),
                      });
}

// Every program that knows the fog declares the block of the lights and, on the modern tier, the cells of its grid.
void Renderer3D::State::bindLights(gpu::Device::Bindings& bindings, const View& view, const graphics::Buffer& lights) const {
    bindings.uniformBuffers[kLightsBlock] = {.buffer = lights.getGpuBuffer()};
    bindings.storageBuffers[kFogStorage] = getFogCells(view);
}

gpu::Device::Buffer Renderer3D::State::getFogCells(const View& view) const noexcept {
    return view.gathersFog ? view.fogGrid.getCells() : noFogCells.getGpuBuffer();
}

// A point of the world, with a w of 1, or a direction, with a w of 0, in the space of the camera.
math::Vec3 Renderer3D::State::turnIntoView(const math::Mat4& view, math::Vec3 vector, float w) noexcept {
    const math::Vec4 turned = view * math::Vec4::fromVec3(vector, w);
    return turned.getXyz();
}

// The first three directional, spot and point lights that the view takes in its order and that ask for contact shadows take the green, blue and alpha channels of the occlusion image in turn, where the effects of the view write them, and the fourth extra of each holds its channel.
void Renderer3D::State::assignContactShadows(View& view, std::size_t taken) const {
    view.contactCount = 0;
    view.screenShadowsCut = 0;
    const bool written = (static_cast<std::uint8_t>(view.outputs.occlusion) & static_cast<std::uint8_t>(gpu::Device::ColorMask::Green)) != 0;
    if (!written) {
        return;
    }

    const std::span<const lighting3d::Light3D> lights = getLights(view);
    for (std::size_t index = 0; index < taken; ++index) {
        const lighting3d::Light3D& light = lights[view.lightCandidates[index].place];
        if (!light.contactShadows || !light.canCastShadows()) {
            continue;
        }

        if (view.contactCount == view.contactLights.size()) {
            ++view.screenShadowsCut;
            continue;
        }

        const int channel = static_cast<int>(view.contactCount) + 1;
        view.lightRecords[index].extra[3] += static_cast<float>(channel);
        view.contactLights[view.contactCount] = {
            .direction = turnIntoView(view.viewMatrix, light.direction, 0.0F),
            .position = turnIntoView(view.viewMatrix, light.position, 1.0F),
            .positional = light.type != lighting3d::Light3D::Type::Directional,
            .range = light.range,
            .channel = channel,
        };
        ++view.contactCount;
    }
}

// The directional, spot and point lights that cast their shadows as volumes or onto a plane take the channels of the occlusion image that contact shadows leave, in the order of the view, or share the channel of their own contact shadows, so the first three lights of the view that take a channel cast them. The fourth extra of each holds its channel.
void Renderer3D::State::assignScreenShadows(View& view, std::size_t taken) const {
    view.screenShadowCount = 0;
    view.screenShadowsRefused = 0;
    const std::span<const lighting3d::Light3D> lights = getLights(view);
    std::size_t channels = view.contactCount;
    for (std::size_t index = 0; index < taken; ++index) {
        const lighting3d::Light3D& light = lights[view.lightCandidates[index].place];
        if (!light.castsShadows || !light.canCastShadows() || light.shadowMethod == lighting3d::Light3D::ShadowMethod::Map) {
            continue;
        }

        if (!deviceSupport.getScreenStencilFormat()) {
            ++view.screenShadowsRefused;
            continue;
        }

        LightRecord& record = view.lightRecords[index];
        if (getChannel(record) == 0) {
            if (channels == view.screenShadows.size()) {
                ++view.screenShadowsCut;
                continue;
            }

            ++channels;
            record.extra[3] += static_cast<float>(channels);
        }

        view.screenShadows[view.screenShadowCount] = {.place = view.lightCandidates[index].place, .channel = getChannel(record)};
        ++view.screenShadowCount;
    }
}

// The depth of a point along the camera is minus its z in the space of the view, the third row of the view matrix negated, and the motion of the G-buffer takes the matrix and the row of the frame before, that matrix with the jitter of this frame, so the motion holds no jitter. Logarithmic depth replaces the depth of clip space with one that is linear in that depth and meets the near and far values of the graphics API at the near and far planes, through the w of clip space that the projection gives each depth, so the view clips there for every projection.
void Renderer3D::State::placeDepth(View& view) const {
    const std::array<float, 16>& matrix = view.viewMatrix.values;
    const std::array<float, 16>& previous = view.previousViewMatrix.values;
    view.block.viewProjection = view.viewProjection.values;
    view.block.depthRow = {-matrix[2], -matrix[6], -matrix[10], -matrix[14]};
    view.block.previousViewProjection = (applyJitter(view.previousSteadyProjection, view.jitter, view.width, view.height) * view.previousViewMatrix).values;
    view.block.previousDepthRow = {-previous[2], -previous[6], -previous[10], -previous[14]};
    const bool parallel = view.camera.projection == Camera3D::Projection::Orthographic;
    view.block.pixels = {static_cast<float>(view.width), static_cast<float>(view.height), getViewPixelsPerPoint(view), parallel ? 1.0F : 0.0F};

    // The camera and its axes, which the rows of the view matrix hold, keep the times of the world that the upload of the frame gives them.
    const math::Vec3 eye = view.camera.position;
    view.block.eye = {eye.x, eye.y, eye.z};
    view.block.right = {matrix[0], matrix[4], matrix[8]};
    view.block.up = {matrix[1], matrix[5], matrix[9], 0.0F};
    view.block.clipDepth = {};

    // A depth of the image turns into the depth of clip space by the range of the graphics API, and then into the distance along the camera by the rows of the projection that give the z and the w of clip space.
    const std::array<float, 16>& projected = view.projection.values;
    const bool fromNegativeOne = depth.depthRange == math::Mat4::DepthRange::NegativeOneToOne;
    const float spread = fromNegativeOne ? 2.0F : 1.0F;
    const float start = fromNegativeOne ? -1.0F : 0.0F;
    view.depthNumbers = {-projected[15] * spread, projected[14] - projected[15] * start, -projected[11] * spread, projected[10] - projected[11] * start};
    view.logDepth = {};
    view.fragmentDistance = {};
    if (!view.logarithmicDepth) {
        return;
    }

    const float nearPlane = view.camera.nearPlane;
    const float farPlane = view.camera.farPlane;
    const std::array<float, 16>& projection = view.projection.values;
    const float nearW = projection[15] - projection[11] * nearPlane;
    const float farW = projection[15] - projection[11] * farPlane;
    const bool negativeOne = depth.depthRange == math::Mat4::DepthRange::NegativeOneToOne;
    const float nearValue = depth.reversedDepth ? 1.0F : (negativeOne ? -1.0F : 0.0F);
    const float farValue = depth.reversedDepth ? 0.0F : 1.0F;
    const float scale = (farValue * farW - nearValue * nearW) / (farPlane - nearPlane);
    view.block.clipDepth = {scale, nearValue * nearW - scale * nearPlane, 0.0F, 0.0F};
    view.logDepth = {1.0F / nearPlane, 1.0F / std::log2(farPlane / nearPlane), depth.reversedDepth ? 1.0F : 0.0F, 1.0F / farPlane};

    // A fragment takes its distance from the w of clip space, which the reciprocal of the w of its position holds and which grows with the distance through every projection that takes logarithmic depth.
    view.fragmentDistance = {projection[15] / projection[11], -1.0F / projection[11], 0.0F, 0.0F};
}

// The frame thread owns the buffers and the programs of the GPU, so it makes them and asks whether they compiled before the views choose their lights on the workers.
void Renderer3D::State::prepareLightCulling(View& view) {
    view.culledLights = false;
    if (!computesClusters || view.picks) {
        return;
    }

    if (!view.lightCulling) {
        view.lightCulling.emplace(device, *clustersShader, lightBudget + static_cast<std::uint32_t>(kMaxBoxes));
    }

    view.culledLights = view.lightCulling->isReady();
}

void Renderer3D::State::buildClusters(View& view, std::size_t globals, std::size_t taken) const {
    const std::span<const lighting3d::Light3D> lights = getLights(view);
    view.clusterLights.clear();
    for (std::size_t index = globals; index < taken; ++index) {
        const lighting3d::Light3D& light = lights[view.lightCandidates[index].place];
        view.clusterLights.push_back({.position = light.position, .range = light.range, .index = static_cast<std::uint16_t>(index)});
    }

    // The decals follow the lights in the list of each cluster, by the sphere around their box.
    for (std::size_t index = 0; index < view.decals.size(); ++index) {
        const RenderWorld3D::DecalOptions& decal = view.world->getDecals()[view.decals[index].place].options;
        view.clusterLights.push_back({.position = decal.position, .range = decal.size.getLength() * 0.5F, .index = static_cast<std::uint16_t>(taken + index)});
    }

    // The reflection probes and then the grids of light probes end the list the same way.
    for (std::size_t index = 0; index < view.reflectionProbes.size(); ++index) {
        const lighting3d::ReflectionProbe3D& probe = view.world->getReflectionProbes()[view.reflectionProbes[index].place].probe;
        view.clusterLights.push_back({.position = probe.position, .range = probe.getReach(), .index = static_cast<std::uint16_t>(taken + view.decals.size() + index)});
    }

    for (std::size_t index = 0; index < view.lightProbeGrids.size(); ++index) {
        const lighting3d::LightProbeGrid3D& grid = view.world->getLightProbeGrids()[view.lightProbeGrids[index].place].grid;
        view.clusterLights.push_back({.position = grid.position, .range = grid.getReach(view.lightProbeGrids[index].level), .index = static_cast<std::uint16_t>(taken + view.decals.size() + view.reflectionProbes.size() + index)});
    }

    // The first eye of a pair that draws both eyes in one pass lists its lights in the clusters of the group camera, which both eyes read at the pixel of its image where a point lands, by the depth along it.
    const bool stereo = view.eyeLayer == 0;
    const math::Mat4 sightMatrix = stereo ? view.group.getViewMatrix() : view.viewMatrix;
    const LightClusters3D::Frame sight{.view = sightMatrix, .projection = stereo ? view.groupProjection : view.projection, .nearPlane = stereo ? view.group.nearPlane : view.camera.nearPlane, .width = view.width, .height = view.height};
    if (view.culledLights) {
        view.clusters.plan(sight, view.clusterLights);
    } else {
        view.clusters.build(sight, view.clusterLights);
    }

    LightsBlock& block = view.lights;
    const std::array<float, 16>& rows = sightMatrix.values;
    block.depthRow = stereo ? std::array<float, 4>{-rows[2], -rows[6], -rows[10], -rows[14]} : view.block.depthRow;
    block.sideRow = {rows[0], rows[4], rows[8], rows[12]};
    block.logDepth = view.logDepth;
    block.fragmentDistance = view.fragmentDistance;
    block.clusterTiles = view.clusters.getTiles();
    block.clusterSlices = view.clusters.getSlices();
}

// Every view writes the block of its lights, which the programs of its surfaces declare, a view that picks included, whose surfaces take no light.
void Renderer3D::State::prepareLightBuffers(View& view) {
    if (deviceSupport.getTier() == Tier3D::Modern && !noFogCells.isValid()) {
        constexpr std::array<std::uint32_t, 4> kNoCells{};
        noFogCells = device.createBuffer(std::as_bytes(std::span(kNoCells)), {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Immutable, .label = "haylen-fog3d-none"});
    }

    if (view.lightsBuffer.isValid()) {
        return;
    }

    view.lightsBuffer = device.createBuffer(sizeof(LightsBlock), {.usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-lights3d", .announcesLoss = false});
    view.writtenLights.reset();
    view.writtenRecords.clear();
    view.writtenProfiles.clear();
    view.shadowsBuffer = device.createBuffer(sizeof(ShadowPlanner3D::Block), {.usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-shadows3d", .announcesLoss = false});
    view.writtenShadows.reset();
    if (deviceSupport.getTier() == Tier3D::Modern) {
        view.lightRecordsBuffer = device.createBuffer(kProfilesVectors * 4 * sizeof(float) + (2 * lightBudget + kMaxBoxRecords) * sizeof(LightRecord), {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-lights3d-records", .announcesLoss = false});
    }
}

// The records of the lights of a view lie in a storage buffer, or in the first rows of its data image, as large as the light budget, each light with its details, with the most decals, reflection probes and grids of light probes of a view, and the words of its clusters in a storage buffer, or under the records, that keeps its rows while the lists fit them and grows to twice its rows when they do not, up to the rows of a view whose lights each reach every cluster. On a device with compute the dispatches of the frame list the lights of the clusters into their storage buffer, from the boxes that the view planned. A frame whose records or clusters changed writes them, before the images of the frame upload, while the lights block and the shadows block go with the upload when they changed.
void Renderer3D::State::prepareClusters(View& view) {
    const bool storage = deviceSupport.getTier() == Tier3D::Modern;
    bool made = false;

    const int rows = view.clusters.getRows();
    if (rows > view.clusterRows) {
        view.clusterRows = std::min(std::max(rows, view.clusterRows * 2), kMaxClusterRows);
        if (storage) {
            const std::size_t bytes = static_cast<std::size_t>(view.clusterRows) * LightClusters3D::kWidth * 4;
            view.clusterBuffer = device.createBuffer(bytes, {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-clusters3d", .announcesLoss = false});
        } else {
            const int height = kLtcRows + kProfileRows + kLightRows + (view.clusterRows + 1) / 2;
            view.lightImage = device.makeImage({.width = LightClusters3D::kWidth, .height = height, .format = gpu::Device::PixelFormat::Rgba32Float, .kind = gpu::Device::ImageKind::Dynamic, .label = "haylen-lights3d"});
            view.lightPixels.assign(static_cast<std::size_t>(height) * kLightRowFloats, 0.0F);
            std::ranges::copy(ltcCells, view.lightPixels.begin());
            view.writtenRecords.clear();
            view.writtenProfiles.clear();
        }

        made = true;
    }

    view.recordsChanged = view.writtenRecords != view.lightRecords;
    const std::span<const lighting3d::LightProfile3D> profiles = view.world->getLightProfiles();
    const bool profilesChanged = !std::ranges::equal(view.writtenProfiles, profiles);
    const bool clustersChanged = made || view.clusters.isChanged();
    if (storage) {
        if (profilesChanged) {
            writeLightProfiles(view);
            device.writeBuffer(view.lightRecordsBuffer, 0, std::as_bytes(std::span(view.profileSamples)));
        }

        const int recordRows = view.recordsChanged ? writeLightRecords(view) : 0;
        if (recordRows > 0) {
            device.writeBuffer(view.lightRecordsBuffer, kProfilesVectors * 4 * sizeof(float), std::as_bytes(std::span(view.writtenRecords)));
        }

        if (clustersChanged && view.culledLights) {
            view.lightCulling->dispatch(composer, view.clusters, view.clusterBuffer);
        } else if (clustersChanged) {
            device.writeBuffer(view.clusterBuffer, 0, view.clusters.getWords());
        }

        return;
    }

    // A dynamic image takes one region of a level in a frame, so the rows of the profiles, of the records and of the words that changed go up together, and a new image takes the cells of the table of rectangle lights with them.
    constexpr int kRecordRow = kLtcRows + kProfileRows;
    constexpr int kWordRows = kRecordRow + kLightRows;
    int firstRow = kWordRows;
    int endRow = 0;
    if (profilesChanged) {
        writeLightProfiles(view);
        firstRow = kLtcRows;
        endRow = kRecordRow;
    }

    if (view.recordsChanged) {
        const int recordRows = writeLightRecords(view);
        firstRow = std::min(firstRow, kRecordRow);
        endRow = std::max(endRow, kRecordRow + recordRows);
    }

    if (clustersChanged) {
        const int texelRows = writeClusterHalves(view, rows);
        firstRow = std::min(firstRow, kWordRows);
        endRow = kWordRows + texelRows;
    }

    if (made) {
        firstRow = 0;
    }

    if (endRow <= firstRow) {
        return;
    }

    const std::span<const float> pixels = std::span(view.lightPixels).subspan(static_cast<std::size_t>(firstRow) * kLightRowFloats, static_cast<std::size_t>(endRow - firstRow) * kLightRowFloats);
    composer.addImageWrite({.image = view.lightImage.get(), .region = {0, firstRow, LightClusters3D::kWidth, endRow - firstRow}, .pixels = std::as_bytes(pixels)});
}

// The records of the lights of a view become the ones it holds, and on the portable tier they also fill the first rows of the texels of its data image, with zeros after the last one. This returns the count of the rows of texels that the records take.
int Renderer3D::State::writeLightRecords(View& view) {
    view.writtenRecords = view.lightRecords;
    const std::span<const std::byte> bytes = std::as_bytes(std::span(view.writtenRecords));
    stats.uploadedBytes += bytes.size();
    const int recordRows = static_cast<int>((view.writtenRecords.size() + kLightRecordsPerRow - 1) / kLightRecordsPerRow);
    if (deviceSupport.getTier() == Tier3D::Modern) {
        return recordRows;
    }

    const auto target = view.lightPixels.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(kLtcRows + kProfileRows) * kLightRowFloats);
    std::ranges::copy(bytes, std::as_writable_bytes(std::span(target, view.lightPixels.end())).begin());
    const std::size_t floats = bytes.size() / sizeof(float);
    std::fill(target + static_cast<std::ptrdiff_t>(floats), target + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(recordRows) * kLightRowFloats), 0.0F);
    return recordRows;
}

// The profiles of the world of a view become the ones it holds, their samples one after another with zeros after the last one, which on the portable tier also fill the rows of the data image before the records.
void Renderer3D::State::writeLightProfiles(View& view) {
    const std::span<const lighting3d::LightProfile3D> profiles = view.world->getLightProfiles();
    view.writtenProfiles.assign(profiles.begin(), profiles.end());
    view.profileSamples.assign(kProfilesVectors * 4, 0.0F);
    for (std::size_t profile = 0; profile < profiles.size(); ++profile) {
        std::ranges::copy(profiles[profile].getSamples(), view.profileSamples.begin() + static_cast<std::ptrdiff_t>(profile * kProfileVectors * 4));
    }

    stats.uploadedBytes += view.profileSamples.size() * sizeof(float);
    if (deviceSupport.getTier() == Tier3D::Modern) {
        return;
    }

    std::ranges::copy(view.profileSamples, view.lightPixels.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(kLtcRows) * kLightRowFloats));
}

// The words of the clusters fill the rows of texels under the records, two words in a texel as the floats of their lower and upper halves, with zeros after the last one, and this returns the count of those rows.
int Renderer3D::State::writeClusterHalves(View& view, int rows) {
    const std::span<const std::uint16_t> halves = view.clusters.getHalves();
    const int texelRows = (rows + 1) / 2;
    const auto target = view.lightPixels.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(kLtcRows + kProfileRows + kLightRows) * kLightRowFloats);
    for (std::size_t index = 0; index < halves.size(); ++index) {
        target[static_cast<std::ptrdiff_t>(index)] = static_cast<float>(halves[index]);
    }

    std::fill(target + static_cast<std::ptrdiff_t>(halves.size()), target + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(texelRows) * kLightRowFloats), 0.0F);
    return texelRows;
}

// The lights of the view that cast shadows take tiles of the shadow atlas: the first directional light its cascades, and each spot light a tile and each point light six, which the shadow cache places once every view planned, while the others light without shadows. The lights block keeps the first tile of each light plus 1 in the third number of its extras, 0 for a light without shadows.
void Renderer3D::State::planShadows(View& view, std::size_t taken) const {
    const std::span<const lighting3d::Light3D> lights = getLights(view);
    const Camera3D& sight = getSightCamera(view);
    planner.begin(view.shadows, sight, getPlannedQuality(view).shadows, getShadowShares(view));
    view.shadowLights = 0;
    view.shadowsCut = 0;
    for (std::size_t index = 0; index < taken; ++index) {
        const lighting3d::Light3D& light = lights[view.lightCandidates[index].place];
        if (!light.castsShadows || !light.canCastShadows() || light.shadowMethod != lighting3d::Light3D::ShadowMethod::Map) {
            continue;
        }

        ++view.shadowLights;
        if (!deviceSupport.getShadowFormat()) {
            continue;
        }

        float& first = view.lightRecords[index].extra[2];
        const auto place = static_cast<std::uint32_t>(view.lightCandidates[index].place);
        const auto height = static_cast<float>(view.tile.height);
        switch (light.type) {
        case lighting3d::Light3D::Type::Directional:
            view.shadowsCut += view.shadows.sun ? 1 : 0;
            first = planner.addSun(view.shadows, *view.world, sight, view.planningProjection, view.grouped ? sight.getViewMatrix() : view.viewMatrix, light);
            break;
        case lighting3d::Light3D::Type::Spot:
            first = planner.addSpot(view.shadows, place, index, light, view.planningViewProjection, sight.getUp(), height);
            view.shadowsCut += first == 0.0F ? 1 : 0;
            break;
        case lighting3d::Light3D::Type::Point:
            first = planner.addPoint(view.shadows, place, index, light, view.planningViewProjection, sight.getUp(), height);
            view.shadowsCut += first == 0.0F ? 1 : 0;
            break;
        case lighting3d::Light3D::Type::Ambient:
        case lighting3d::Light3D::Type::Hemisphere:
        case lighting3d::Light3D::Type::Rectangle:
        case lighting3d::Light3D::Type::Disk:
            break;
        }
    }
}

// The tiles of spot and point lights that the views asked for take their places in the cache, which prepares each of them on the job system, and the shadows block of each view takes what the cache holds for its tiles. A light whose tiles found no room lights its view without shadows.
void Renderer3D::State::cacheShadows() {
    shadowCache.begin(quality.shadows);
    for (std::size_t index = 0; index < viewCount; ++index) {
        View& view = views[index];
        const std::span<const lighting3d::Light3D> lights = getLights(view);
        for (ShadowPlanner3D::Request& request : view.shadows.requests) {
            const lighting3d::Light3D& light = lights[request.light];
            request.entry = shadowCache.request({.world = view.world.get(), .light = request.light, .face = request.face}, light, view.buffer, request.texels, light.shadowMapSize ? 1.0F : view.shadows.shares.local);
        }
    }

    shadowCache.place();

    // clang-format off
    jobs.parallelFor(0, shadowCache.getEntries().size(), 1, [this](std::size_t begin, std::size_t end) {
        for (std::size_t entry = begin; entry < end; ++entry) {
            shadowCache.prepare(entry);
        }
    });
    // clang-format on

    // A light whose tiles found no room lights without shadows in the view that planned it and in the views of its group, which took its lights. The digest of a tile, which changes with its casters, joins the digests of the views that read it, so a view stops holding still when its shadows draw again.
    const std::span<const ShadowCache3D::Entry> entries = shadowCache.getEntries();
    for (std::size_t index = 0; index < viewCount; ++index) {
        View& view = views[index];
        std::optional<std::size_t> cut;
        for (const ShadowPlanner3D::Request& request : view.shadows.requests) {
            if (request.entry) {
                const ShadowCache3D::Entry& entry = entries[shadowCache.getPlaced(*request.entry)];
                ShadowPlanner3D::setSlot(view.shadows.block, request.slot, entry.slot);
                for (std::size_t other = 0; other < viewCount; ++other) {
                    if (views[other].leader == index) {
                        views[other].digest = fold(views[other].digest, entry.digest);
                    }
                }

                continue;
            }

            // The faces of a point light ask one after the other, so the light counts once.
            view.shadowsCut += cut != request.index ? 1U : 0U;
            cut = request.index;
            for (std::size_t other = 0; other < viewCount; ++other) {
                if (views[other].leader == index) {
                    views[other].lightRecords[request.index].extra[2] = 0.0F;
                }
            }
        }
    }

    for (WorldBuffer& buffer : buffers) {
        buffer.shadowStream.clear();
    }

    localCasters.resize(entries.size());
    localTransparent.resize(entries.size());
    localViews.resize(entries.size());
    localComplete.resize(entries.size());
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const ShadowCache3D::Entry& entry = entries[index];
        std::vector<Draw>& casters = localCasters[index];
        std::vector<Draw>& transparent = localTransparent[index];
        casters.clear();
        transparent.clear();
        if (!entry.isDirty()) {
            ++stats.shadowTilesCached;
            continue;
        }

        // A tile draws through the first view of its world that shows it, or the first that prepares it, and the runs of its casters take their records in the stream of the shadows of the world, so the streams of the views keep their places while the tiles stay.
        std::size_t owner = 0;
        while (views[owner].buffer != entry.buffer) {
            ++owner;
        }

        for (std::size_t view = owner; views[owner].prepares && view < viewCount; ++view) {
            owner = views[view].buffer == entry.buffer && !views[view].prepares ? view : owner;
        }

        const RenderWorld3D::Instances instances = entry.key.world->getInstances();
        const math::Frustum3D frustum = math::Frustum3D::fromMatrix(entry.tile.viewProjection, depth.depthRange);
        Stream& stream = buffers[entry.buffer].shadowStream;
        stream.casts.clear();
        stream.castRanges.clear();
        for (const ShadowPlanner3D::Caster& caster : entry.tile.casters) {
            addCaster(casters, stream, caster, frustum, instances);
        }

        for (const ShadowPlanner3D::Caster& caster : entry.tile.transparent) {
            addCaster(transparent, stream, caster, frustum, instances);
        }

        joinRuns(casters, buffers[entry.buffer].shadowStream, instances, true);
        joinRuns(transparent, buffers[entry.buffer].shadowStream, instances, true);
        localViews[index] = owner;
    }
}

// The shadow maps take the texels of the quality, or the most that a light in the worlds of the views asks for, before the views plan. They grow with such a light at once and shrink only once the quality changes, so a light that comes and goes never makes the atlas again in every frame. An atlas of another size leaves with the frame, and the first frame that reads the new one draws every tile again.
void Renderer3D::State::resizeShadows() {
    int size = std::max(shadowMapSize, quality.shadows.mapSize);
    for (std::size_t index = 0; index < viewCount; ++index) {
        if (views[index].leader != index) {
            continue;
        }

        for (const lighting3d::Light3D& light : views[index].world->getLights()) {
            const bool casts = light.visible && light.castsShadows && light.shadowMethod == lighting3d::Light3D::ShadowMethod::Map;
            size = std::max(size, casts ? light.shadowMapSize.value_or(0) : 0);
        }
    }

    if (size == shadowMapSize) {
        return;
    }

    shadowMapSize = size;
    const int before = planner.getAtlasWidth();
    planner.resize(size);
    if (planner.getAtlasWidth() != before) {
        shadowAtlas = {};
    }
}

// The atlas and its sampler, which compares depths by the direction of depth and blends the comparisons of four texels where the format takes it, are made the first time a view casts shadows. A device that samples no depth format draws its views without shadows, one without the moments filters the shadows of their lights by the percentage-closer filter, and one without the transmittance map casts the shadows of transmissive surfaces into the atlas and none of blended ones.
void Renderer3D::State::prepareShadows() {
    const bool planned = std::ranges::any_of(std::span(views).first(viewCount), [](const View& view) { return view.shadows.hasTiles(); });
    if (planned && !shadowAtlas.isValid()) {
        shadowAtlas = device.createAttachment({.width = planner.getAtlasWidth(), .height = planner.getAtlasHeight(), .format = *deviceSupport.getShadowFormat(), .kind = gpu::Device::ImageKind::DepthStencil, .label = "haylen-shadows3d"}, "3D shadow maps");
        prepareShadowSampler();
    }

    if (planned) {
        prepareScreenTexels();
    }

    noteShadows();
}

// The views of a group camera share the plan of the shadows of the view leading them, whose lights count once.
void Renderer3D::State::noteShadows() {
    std::size_t lights = 0;
    std::size_t cut = 0;
    std::size_t refused = 0;
    std::size_t translucent = 0;
    std::size_t caustics = 0;
    for (std::size_t index = 0; index < viewCount; ++index) {
        const View& view = views[index];
        if (view.leader != index) {
            continue;
        }

        lights += view.shadowLights;
        cut += view.shadowsCut;
        refused += view.shadows.momentsRefused;
        translucent += view.shadows.hasTiles() ? view.blendedDraws + view.transmissiveDraws : 0;
        for (const ShadowPlanner3D::Tile& tile : std::span(view.shadows.cascades).first(view.shadows.cascadeCount)) {
            caustics += countCaustics(tile, view.world->getInstances());
        }
    }

    for (const ShadowCache3D::Entry& entry : shadowCache.getEntries()) {
        caustics += countCaustics(entry.tile, entry.key.world->getInstances());
    }

    if (!deviceSupport.getShadowFormat()) {
        degradations.add(Degradation3D::Kind::Shadows, lights, deviceSupport.getReason(Degradation3D::Kind::Shadows));
        return;
    }

    const bool blends = device.getGpu().getCapabilities().getFormat(*deviceSupport.getShadowFormat()).compareFilter;
    degradations.add(Degradation3D::Kind::ShadowsCut, cut, "The shadow atlas holds the shadow maps of one directional light and of a bounded number of spot and point lights in a 3D view, so the lights past them light without shadows. Turn \"castsShadows\" off on the lights whose shadows matter least.");
    degradations.add(Degradation3D::Kind::ShadowAtlas, planner.isReduced() ? lights : 0, deviceSupport.getReason(Degradation3D::Kind::ShadowAtlas), core::Log::Level::Info);
    degradations.add(Degradation3D::Kind::ShadowTiles, shadowCache.getReducedCount(), "The spot and point lights in sight ask for more texels than the shadow atlas holds, so the largest of their shadow maps draw at a smaller size.", core::Log::Level::Info);
    degradations.add(Degradation3D::Kind::ShadowEdges, blends ? 0 : lights, deviceSupport.getReason(Degradation3D::Kind::ShadowEdges), core::Log::Level::Info);
    degradations.add(Degradation3D::Kind::ShadowFilter, refused, deviceSupport.getReason(Degradation3D::Kind::ShadowFilter));
    degradations.add(Degradation3D::Kind::ShadowTransmittance, planner.drawsTransmittance() ? 0 : translucent, deviceSupport.getReason(Degradation3D::Kind::ShadowTransmittance));
    degradations.add(Degradation3D::Kind::Caustics, caustics, deviceSupport.getReason(Degradation3D::Kind::Caustics));
}

// The transparent casters of a tile whose materials focus caustics on a device whose tier draws none.
std::size_t Renderer3D::State::countCaustics(const ShadowPlanner3D::Tile& tile, const RenderWorld3D::Instances& instances) const {
    if (deviceSupport.getTier() == Tier3D::Modern) {
        return 0;
    }

    // clang-format off
    return static_cast<std::size_t>(std::ranges::count_if(tile.transparent, [&instances](const ShadowPlanner3D::Caster& caster) {
        const std::uint32_t slot = instances.meshes[caster.place].getSubmeshes(caster.level)[caster.submesh].material;
        return getMaterial(instances.materials[caster.place], slot).getOptions().caustics;
    }));
    // clang-format on
}

// The transmittance map and the moments lie over the shadow atlas at a size of their own, so a tile reads them at the texture coordinates of its depths, as the first two layers of the light, which stay from the first frame on in which a light takes a variance filter or a tile has transparent casters. The lit surfaces read the transmittance map only in the tiles whose transparent casters drew their part of it. The records of the reflection probes name the layers after them, so the frame asks for them before it writes any.
void Renderer3D::State::prepareShadowLayers() {
    static_assert(kTransmittanceFormat == LightLayers3D::kFormat && kMomentsFormat == LightLayers3D::kFormat);
    bool moments = false;
    bool transparent = false;
    for (std::size_t index = 0; index < viewCount; ++index) {
        const ShadowPlanner3D::Plan& plan = views[index].shadows;
        moments = moments || plan.moments;
        for (std::size_t cascade = 0; cascade < plan.cascadeCount; ++cascade) {
            transparent = transparent || !plan.cascades[cascade].transparent.empty();
        }
    }

    for (const ShadowCache3D::Entry& entry : shadowCache.getEntries()) {
        transparent = transparent || !entry.tile.transparent.empty();
    }

    if (moments || transparent) {
        lightLayers.requireShadows();
    }
}

// A texel takes the place of each image of the light of the screen that a surface has none of: black for reflections and indirect light that nothing found, and white for shares that hold no light back. An array of a texel for each eye takes it in a pass of two views.
void Renderer3D::State::prepareScreenTexels() {
    if (blackTexel.isValid()) {
        return;
    }

    constexpr std::size_t kTexelBytes = 4;
    constexpr std::array<std::byte, kTexelBytes * gpu::Device::kMultiviewViews> kBlack{};
    std::array<std::byte, kBlack.size()> white{};
    white.fill(std::byte{0xFF});
    // clang-format off
    const auto make = [&](std::span<const std::byte> layers, std::string_view label) {
        const std::array<std::span<const std::byte>, 1> levels{layers};
        const auto count = static_cast<int>(layers.size() / kTexelBytes);
        return device.makeImage({.type = count > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat, .width = 1, .height = 1, .layers = count, .format = ViewEffect3D::kOcclusionFormat, .levels = levels, .label = label});
    };
    // clang-format on
    blackTexel = make(std::span(kBlack).first(kTexelBytes), "haylen-light3d-black");
    blackLayers = make(kBlack, "haylen-light3d-black-layers");
    whiteTexel = make(std::span(white).first(kTexelBytes), "haylen-light3d-white");
    whiteLayers = make(white, "haylen-light3d-white-layers");
}

void Renderer3D::State::prepareScaleShader() {
    if (!scaleShader) {
        scaleShader = shaders.get("scale3d");
        scaleShader->prepare(device);
    }
}

// The comparison sampler of the shadows, which filters the comparisons of the nearest texels where the format of the atlas lets it.
void Renderer3D::State::prepareShadowSampler() {
    if (shadowSampler.isValid()) {
        return;
    }

    gpu::Device& gpu = device.getGpu();
    const bool filters = gpu.getCapabilities().getFormat(*deviceSupport.getShadowFormat()).compareFilter;
    const gpu::Device::Filter filter = filters ? gpu::Device::Filter::Linear : gpu::Device::Filter::Nearest;
    const gpu::Device::CompareFunction compare = depth.reversedDepth ? gpu::Device::CompareFunction::GreaterEqual : gpu::Device::CompareFunction::LessEqual;
    shadowSampler = device.makeSampler({.minification = filter, .magnification = filter, .compare = compare, .label = "haylen-shadows3d"});
}

// A buffer without room for the world, or new to it, takes the record of every instance, and the others take the instances that changed, whose world matrix of the frame before is the one their record held. The instances that moved in the frame before take their own matrix as that of the frame before, so they show no motion while they hold still. The batches of the places that changed or moved write their copies the same way. The records of the deformed instances and of those with attributes take their links again when the images of the world laid their blocks out again.
void Renderer3D::State::writeInstances(WorldBuffer& buffer, RenderWorld3D& world) {
    const bool placesChanged = !world.getChanged().empty();
    buffer.changed = world.hasChanged();
    buffer.tracedChanged = buffer.scene && buffer.scene->isTouched(world);
    buffer.batches.resize(world.size());
    if (!buffer.buffer.isValid() || buffer.capacity < world.size()) {
        buffer.capacity = std::max({kInitialCapacity, world.size(), buffer.capacity * 2});
        buffer.buffer = device.createBuffer(buffer.capacity * kInstanceRecordSize, getRecordOptions("haylen-instances3d"));
        reserveIndices(buffer.capacity);
        writeAllInstances(buffer, world);
        world.clearChanged();
        buffer.changed = true;
        return;
    }

    followOrigin(buffer, world);
    const RenderWorld3D::Instances instances = world.getInstances();
    buffer.transforms.resize(world.size());
    buffer.identities.resize(world.size(), kNoIdentity);
    buffer.records.resize(world.size());
    buffer.tints.resize(world.size());
    buffer.moving.clear();
    const bool linksMoved = buffer.deformations.hasMoved() || buffer.attributes.hasMoved();
    const std::vector<std::uint32_t> reordered = findReordered(buffer, world);
    if (!buffer.moved.empty() || placesChanged || linksMoved || !reordered.empty()) {
        ++recordRevision;
        buffer.revision = recordRevision;
    }

    // An instance new to its place, or one that teleported, starts without motion.
    for (const std::uint32_t place : world.getChanged()) {
        if (place >= world.size()) {
            continue;
        }

        const std::uint64_t identity = getIdentity(instances, place);
        if (buffer.identities[place] != identity || instances.teleported[place] != 0) {
            buffer.identities[place] = identity;
            buffer.transforms[place] = instances.transforms[place];
            buffer.batches[place].transforms.clear();
        }
    }

    collectChangedRecords(buffer, world);
    for (const std::uint32_t place : reordered) {
        if (std::ranges::find(changedRecords, place) == changedRecords.end()) {
            changedRecords.push_back(place);
        }
    }

    assembleRecords(buffer, instances);
    for (const std::uint32_t place : changedRecords) {
        const bool batchMoves = writeBatch(buffer, instances, place);
        if (buffer.transforms[place] != instances.transforms[place] || batchMoves) {
            buffer.transforms[place] = instances.transforms[place];
            buffer.moving.push_back(place);
        }
    }

    if (linksMoved) {
        writeLinks(buffer, world);
    }

    writeRecords<InstanceRecord3D>(buffer.buffer, buffer.records);
    std::swap(buffer.moved, buffer.moving);
    world.clearChanged();
}

// The generation of the blocks that order the records of a batch, and 0 for one whose records follow the app.
std::uint32_t Renderer3D::State::getBlocksGeneration(const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept {
    return instances.drawsBlocks(place) ? instances.batches[place].blocks.getGeneration() : 0U;
}

// The blocks of a batch may take a new order while its copies stand still, and a material changes without its world, so the batches whose blocks changed and those whose surfaces started or stopped to blend take their records again.
std::vector<std::uint32_t> Renderer3D::State::findReordered(const WorldBuffer& buffer, const RenderWorld3D& world) {
    const RenderWorld3D::Instances instances = world.getInstances();
    std::vector<std::uint32_t> places;
    for (const std::uint32_t place : world.getBlocked()) {
        if (buffer.batches[place].blocks != getBlocksGeneration(instances, place)) {
            places.push_back(place);
        }
    }

    return places;
}

// The world matrices of the frame before move with the origin of the world, so an instance that stands still in the world shows no motion.
void Renderer3D::State::followOrigin(WorldBuffer& buffer, const RenderWorld3D& world) {
    const math::DVec3 offset = world.getOrigin() - buffer.origin;
    buffer.origin = world.getOrigin();
    if (offset == math::DVec3{}) {
        return;
    }

    for (math::Mat4& transform : buffer.transforms) {
        transform = offset.rebase(transform);
    }

    for (BatchBuffer& batch : buffer.batches) {
        for (math::Mat4& transform : batch.transforms) {
            transform = offset.rebase(transform);
        }
    }
}

// The places whose records the frame writes, those of the instances that moved in the frame before and of those that changed, each of them once, so a batch that moves in every frame keeps the matrices of the frame before.
void Renderer3D::State::collectChangedRecords(WorldBuffer& buffer, const RenderWorld3D& world) {
    changedRecords.clear();
    recordMarks.resize(std::max(recordMarks.size(), world.size()));
    for (const std::span<const std::uint32_t> places : {std::span<const std::uint32_t>(buffer.moved), world.getChanged()}) {
        for (const std::uint32_t place : places) {
            if (place < world.size() && recordMarks[place] == 0) {
                recordMarks[place] = 1;
                changedRecords.push_back(place);
            }
        }
    }

    for (const std::uint32_t place : changedRecords) {
        recordMarks[place] = 0;
    }
}

// Assembles the records of the places of `changedRecords`, whose world matrices of the frame before are those that the buffer holds.
void Renderer3D::State::assembleRecords(WorldBuffer& buffer, const RenderWorld3D::Instances& instances) {
    for (const std::uint32_t place : changedRecords) {
        const InstanceAttributes3D::Range attributes = buffer.attributes.getRange(place);
        InstanceRecord3D& record = buffer.records[place];
        record.deform = static_cast<float>(buffer.deformations.getDirectory(place));
        record.firstAttribute = static_cast<float>(attributes.first);
        record.attributeCount = attributes.getRecordCount();
        record.identity = getRecordIdentity(instances.slots[place], 0);
        buffer.tints.set(place, instances.tints[place]);
    }

    InstanceAssembly3D::writeInstances({.places = changedRecords, .transforms = instances.transforms, .previous = buffer.transforms, .tints = buffer.tints.getLinear(), .customData = instances.customData}, buffer.records);
}

// The records of an instance and of the copies of its batch take the links that the images of the world give them now, and keep the matrices they hold, so the motion of the frame stays.
void Renderer3D::State::writeLinks(WorldBuffer& buffer, const RenderWorld3D& world) {
    for (const std::span<const std::uint32_t> places : {world.getDeformed(), world.getAttributed()}) {
        for (const std::uint32_t place : places) {
            const auto directory = static_cast<float>(buffer.deformations.getDirectory(place));
            const auto firstAttribute = static_cast<float>(buffer.attributes.getRange(place).first);
            InstanceRecord3D& record = buffer.records[place];
            if (record.deform != directory || record.firstAttribute != firstAttribute) {
                record.deform = directory;
                record.firstAttribute = firstAttribute;
                changedRecords.push_back(place);
            }

            BatchBuffer& batch = buffer.batches[place];
            const float shift = firstAttribute - batch.firstAttribute;
            if (batch.records.empty() || (batch.records.front().deform == directory && shift == 0.0F)) {
                continue;
            }

            for (InstanceRecord3D& copy : batch.records) {
                copy.deform = directory;
                copy.firstAttribute += shift;
            }

            batch.firstAttribute = firstAttribute;
            const std::span<const InstanceRecord3D> written = batch.records;
            device.writeBuffer(batch.buffer, 0, std::as_bytes(written));
            stats.uploadedBytes += written.size_bytes();
        }
    }
}

void Renderer3D::State::writeAllInstances(WorldBuffer& buffer, const RenderWorld3D& world) {
    if (world.size() == 0) {
        return;
    }

    const RenderWorld3D::Instances instances = world.getInstances();
    buffer.origin = world.getOrigin();
    buffer.transforms.assign(instances.transforms.begin(), instances.transforms.end());
    buffer.identities.resize(world.size());
    for (std::size_t place = 0; place < world.size(); ++place) {
        buffer.identities[place] = getIdentity(instances, place);
    }

    buffer.moved.clear();
    buffer.records.resize(world.size());
    buffer.tints.resize(world.size());
    ++recordRevision;
    buffer.revision = recordRevision;
    changedRecords.resize(world.size());
    std::iota(changedRecords.begin(), changedRecords.end(), 0U);
    assembleRecords(buffer, instances);

    const std::span<const InstanceRecord3D> written = buffer.records;
    device.writeBuffer(buffer.buffer, 0, std::as_bytes(written));
    stats.uploadedBytes += written.size_bytes();
    for (std::uint32_t place = 0; place < world.size(); ++place) {
        buffer.batches[place].transforms.clear();
        static_cast<void>(writeBatch(buffer, instances, place));
    }
}

// The records of the instances lie in a storage buffer on the modern tier, which the draws read by the indices of their vertex streams, and in a vertex buffer that steps once for each instance on the portable tier.
graphics::Buffer::Options Renderer3D::State::getRecordOptions(std::string_view label) const noexcept {
    const bool storage = deviceSupport.getTier() == Tier3D::Modern;
    return {.usage = {.vertex = !storage, .storage = storage}, .update = gpu::Device::BufferUpdate::Dynamic, .label = label, .announcesLoss = false};
}

// The vertex buffer of the indices 0, 1, 2 and on, which a draw of one instance reads at the offset of its place and a draw of a batch from its start, holds as many as the largest world or batch of the modern tier.
void Renderer3D::State::reserveIndices(std::size_t count) {
    if (deviceSupport.getTier() != Tier3D::Modern || indexCapacity >= count) {
        return;
    }

    indexCapacity = std::max({kInitialCapacity, count, indexCapacity * 2});
    std::vector<std::uint32_t> indices(indexCapacity);
    std::iota(indices.begin(), indices.end(), 0U);
    instanceIndices = device.createBuffer(std::as_bytes(std::span(indices)), {.usage = {.vertex = true, .storage = !cullingPrograms.empty()}, .update = gpu::Device::BufferUpdate::Immutable, .label = "haylen-instance-indices3d"});
}

// A stream holds the records of the runs of its draws one after another, gathered from the copy of the records of its world. A stream with the places of the frame before takes again only the records that changed, and one with other places takes every record. On the modern tier it holds the places of the runs alone, the indices of their records in the storage buffer of the world, which it takes again only when the places change.
void Renderer3D::State::writeStream(Stream& stream, const WorldBuffer& buffer) {
    if (stream.runPlaces.empty()) {
        return;
    }

    if (deviceSupport.getTier() == Tier3D::Modern) {
        writeStreamIndices(stream);
        return;
    }

    const bool samePlaces = stream.buffer.isValid() && stream.places == stream.runPlaces && stream.writtenBatchRuns == stream.batchRuns;
    if (samePlaces && stream.revision == buffer.revision) {
        return;
    }

    const std::size_t count = stream.runPlaces.size();
    if (!stream.buffer.isValid() || stream.capacity < count) {
        stream.capacity = std::max({kInitialCapacity, count, stream.capacity * 2});
        stream.buffer = device.createBuffer(stream.capacity * kInstanceRecordSize, {.usage = {.vertex = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-runs3d", .announcesLoss = false});
    }

    stream.records.resize(count);
    stream.revision = buffer.revision;
    changedRecords.clear();
    auto run = stream.batchRuns.begin();
    for (std::size_t index = 0; index < count; ++index) {
        while (run != stream.batchRuns.end() && index >= std::size_t{run->first} + run->count) {
            ++run;
        }

        const bool batched = run != stream.batchRuns.end() && index >= run->first;
        const InstanceRecord3D& record = (batched ? buffer.batches[run->place].records : buffer.records)[stream.runPlaces[index]];
        if (samePlaces && stream.records[index] == record) {
            continue;
        }

        stream.records[index] = record;
        changedRecords.push_back(static_cast<std::uint32_t>(index));
    }

    writeRecords<InstanceRecord3D>(stream.buffer, stream.records);
    stream.places.assign(stream.runPlaces.begin(), stream.runPlaces.end());
    stream.writtenBatchRuns.assign(stream.batchRuns.begin(), stream.batchRuns.end());
}

void Renderer3D::State::writeStreamIndices(Stream& stream) {
    if (stream.buffer.isValid() && stream.places == stream.runPlaces) {
        return;
    }

    const std::size_t count = stream.runPlaces.size();
    if (!stream.buffer.isValid() || stream.capacity < count) {
        stream.capacity = std::max({kInitialCapacity, count, stream.capacity * 2});
        stream.buffer = device.createBuffer(stream.capacity * kInstanceIndexSize, {.usage = {.vertex = true, .storage = !cullingPrograms.empty()}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-runs3d", .announcesLoss = false});
    }

    const std::span<const std::byte> written = std::as_bytes(std::span(stream.runPlaces));
    device.writeBuffer(stream.buffer, 0, written);
    stats.uploadedBytes += written.size_bytes();
    stream.places.assign(stream.runPlaces.begin(), stream.runPlaces.end());
}

// The arguments of the joined draws reach their buffer again only when one of them changes.
void Renderer3D::State::writeArguments(Stream& stream) {
    if (stream.arguments.empty() || (stream.argumentsBuffer.isValid() && stream.writtenArguments == stream.arguments)) {
        return;
    }

    const std::size_t count = stream.arguments.size();
    if (!stream.argumentsBuffer.isValid() || stream.argumentsCapacity < count) {
        stream.argumentsCapacity = std::max({kInitialCapacity, count, stream.argumentsCapacity * 2});
        stream.argumentsBuffer = device.createBuffer(stream.argumentsCapacity * sizeof(DrawArguments), {.usage = {.indirect = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-arguments3d", .announcesLoss = false});
    }

    const std::span<const std::byte> written = std::as_bytes(std::span(stream.arguments));
    device.writeBuffer(stream.argumentsBuffer, 0, written);
    stats.uploadedBytes += written.size_bytes();
    stream.writtenArguments.assign(stream.arguments.begin(), stream.arguments.end());
}

// The modern tier takes the entries of the shells once they change, and the portable one the records that differ from the ones its buffer holds, gathered from the records of the world and of its batches.
void Renderer3D::State::writeShells(ShellStream& stream, const WorldBuffer& buffer, const RenderWorld3D::Instances& instances) {
    if (stream.entries.empty()) {
        return;
    }

    const bool modern = deviceSupport.getTier() == Tier3D::Modern;
    const std::size_t count = stream.entries.size();
    const std::size_t size = modern ? kInstanceIndexSize : sizeof(ShellRecord);
    if (!stream.buffer.isValid() || stream.capacity < count) {
        stream.capacity = std::max({kInitialCapacity, count, stream.capacity * 2});
        stream.buffer = device.createBuffer(stream.capacity * size, {.usage = {.vertex = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-shells3d", .announcesLoss = false});
        stream.writtenEntries.clear();
        stream.records.clear();
    }

    if (modern) {
        if (stream.writtenEntries != stream.entries) {
            const std::span<const std::byte> written = std::as_bytes(std::span(stream.entries));
            device.writeBuffer(stream.buffer, 0, written);
            stats.uploadedBytes += written.size_bytes();
            stream.writtenEntries.assign(stream.entries.begin(), stream.entries.end());
        }

        return;
    }

    const std::size_t written = stream.records.size();
    stream.records.resize(count);
    changedRecords.clear();
    for (std::size_t index = 0; index < count; ++index) {
        const std::uint32_t place = stream.places[index];
        const std::uint32_t entry = stream.entries[index];
        const std::uint32_t kept = entry & ((1U << kShellPlaceBits) - 1U);
        const InstanceRecord3D& record = instances.batches[place].batched ? buffer.batches[place].records[kept] : buffer.records[kept];
        const float shell = static_cast<float>(entry >> kShellPlaceBits) / static_cast<float>(kLastShell);
        ShellRecord& target = stream.records[index];
        if (index < written && target.record == record && target.shell == shell) {
            continue;
        }

        target = {.record = record, .shell = shell};
        changedRecords.push_back(static_cast<std::uint32_t>(index));
    }

    writeRecords<ShellRecord>(stream.buffer, stream.records);
}

// Writes the records at the indices of `changedRecords` in spans of the records next to each other, and joins two spans whose gap is narrower than the share of the records that `kRecordWrites` leaves, so the writes of a frame stay bounded however the changed records scatter.
template <typename Record> void Renderer3D::State::writeRecords(const graphics::Buffer& buffer, std::span<const Record> records) {
    std::ranges::sort(changedRecords);
    const std::size_t gap = records.size() / kRecordWrites;
    std::size_t index = 0;
    while (index < changedRecords.size()) {
        const std::size_t first = changedRecords[index];
        std::size_t last = first;
        while (index < changedRecords.size() && changedRecords[index] <= last + gap + 1) {
            last = std::max<std::size_t>(last, changedRecords[index]);
            ++index;
        }

        const std::span<const Record> written = records.subspan(first, last - first + 1);
        device.writeBuffer(buffer, first * sizeof(Record), std::as_bytes(written));
        stats.uploadedBytes += written.size_bytes();
    }
}

// Gives each copy that shows its record, the mirrored ones after the others, in the order of the blocks or in that of the app.
void Renderer3D::State::assignRecords(const RenderWorld3D::Instances& instances, std::uint32_t place) {
    const RenderWorld3D::Batch& batch = instances.batches[place];
    copyRecords.assign(batch.copies.transforms.size(), InstanceAssembly3D::Copies::kHidden);
    if (instances.drawsBlocks(place)) {
        for (const CopyBlocks3D::Block& block : batch.blocks.getBlocks()) {
            std::uint32_t record = instances.getFirstRecord(place, block);
            for (const std::uint32_t copy : batch.blocks.getOrder().subspan(block.first, block.count)) {
                copyRecords[copy] = record++;
            }
        }

        return;
    }

    const bool turned = instances.isMirrored(place);
    std::uint32_t straight = 0;
    std::uint32_t mirrored = instances.getCopyCount(place, false);
    for (std::size_t copy = 0; copy < copyRecords.size(); ++copy) {
        if (batch.copies.isVisible(copy)) {
            const bool flips = batch.mirrored != 0 && batch.copies.transforms[copy].getLinear().getDeterminant() < 0.0F;
            copyRecords[copy] = flips != turned ? mirrored++ : straight++;
        }
    }
}

// Writes the records of the copies of the batch at the place, the mirrored ones after the others, each placed by the matrix of its instance and tinted by both tints, with the matrix that the record of the copy held as that of the frame before, or its own for a copy new to the buffer, and returns whether a copy moved. A place without a batch keeps no buffer.
bool Renderer3D::State::writeBatch(WorldBuffer& buffer, const RenderWorld3D::Instances& instances, std::uint32_t place) {
    BatchBuffer& kept = buffer.batches[place];
    const RenderWorld3D::Batch& batch = instances.batches[place];
    if (!batch.batched) {
        if (kept.buffer.isValid()) {
            kept = {};
        }

        return false;
    }

    if (batch.written) {
        kept = {.buffer = batch.written->records, .written = true};
        reserveIndices(batch.written->count);
        return false;
    }

    if (kept.written) {
        kept = {};
    }

    const std::uint64_t identity = getIdentity(instances, place);
    const Copies3D& copies = batch.copies;
    const std::size_t count = copies.transforms.size();
    if (kept.identity != identity || kept.transforms.size() != count) {
        kept.identity = identity;
        kept.transforms.clear();
    }

    kept.records.resize(batch.shown);
    if (batch.shown == 0) {
        kept.transforms.clear();
        return false;
    }

    if (!kept.buffer.isValid() || kept.capacity < count) {
        kept.capacity = std::max({std::size_t{16}, count, kept.capacity * 2});
        kept.buffer = device.createBuffer(kept.capacity * kInstanceRecordSize, getRecordOptions("haylen-batch3d"));
        reserveIndices(kept.capacity);
    }

    const bool fresh = kept.transforms.empty();
    kept.transforms.resize(count);
    kept.tints.assign(copies.tints);
    const auto directory = static_cast<float>(buffer.deformations.getDirectory(place));
    const InstanceAttributes3D::Range attributes = buffer.attributes.getRange(place);
    kept.firstAttribute = static_cast<float>(attributes.first);
    kept.blocks = getBlocksGeneration(instances, place);
    assignRecords(instances, place);
    for (std::size_t copy = 0; copy < count; ++copy) {
        if (!copies.isVisible(copy)) {
            continue;
        }

        InstanceRecord3D& record = kept.records[copyRecords[copy]];
        record.deform = directory;
        record.firstAttribute = static_cast<float>(attributes.first + static_cast<int>(copy) * attributes.step);
        record.attributeCount = attributes.getRecordCount();
        record.identity = getRecordIdentity(instances.slots[place], copy);
    }

    const bool moves = InstanceAssembly3D::writeCopies({.model = instances.transforms[place], .tint = buffer.tints.getLinear()[place], .instanceData = instances.customData[place], .transforms = copies.transforms, .tints = kept.tints.getLinear(), .customData = copies.customData, .records = copyRecords, .placed = kept.transforms, .fresh = fresh}, kept.records);
    const std::span<const InstanceRecord3D> written = kept.records;
    device.writeBuffer(kept.buffer, 0, std::as_bytes(written));
    stats.uploadedBytes += written.size_bytes();
    return moves;
}

// The tasks take the storage buffers of their records and their places once the frame wrote them.
void Renderer3D::State::writeCulling(View& view) {
    Stream& stream = view.stream;
    const WorldBuffer& buffer = buffers[view.buffer];
    for (InstanceCulling3D::Task& task : stream.culling.getTasks()) {
        task.records = task.batched ? buffer.batches[task.place].buffer.getGpuBuffer() : buffer.buffer.getGpuBuffer();
        task.places = task.batched && !task.listed ? instanceIndices.getGpuBuffer() : stream.buffer.getGpuBuffer();
    }

    const bool halves = depth.depthRange == math::Mat4::DepthRange::NegativeOneToOne;
    stats.uploadedBytes += stream.culling.write(device, {.viewProjection = view.viewProjection, .width = view.width, .height = view.height, .depthScale = halves ? 0.5F : 1.0F, .depthOffset = halves ? 0.5F : 0.0F, .reversed = depth.reversedDepth});
}

// Every program that a test runs is asked, so they compile side by side.
bool Renderer3D::State::isCullingReady(InstanceCulling3D::Test test) const {
    if (test == InstanceCulling3D::Test::Planes) {
        return cullingPrograms[static_cast<std::size_t>(CullingProgram::Frustum)].isReady(device);
    }

    bool ready = true;
    for (const CullingProgram program : {CullingProgram::Occlusion, CullingProgram::FirstLevel, CullingProgram::Level}) {
        ready = cullingPrograms[static_cast<std::size_t>(program)].isReady(device) && ready;
    }

    return ready;
}

gpu::Device::Pipeline Renderer3D::State::getCullingPipeline(CullingProgram program) const {
    return cullingPrograms[static_cast<std::size_t>(program)].getPipeline(device);
}

// The first view that draws from a stream culls the copies of its draws and of the cascades of its shadows by their planes, before the shadows draw, and the surfaces that hide copies draw their depth for the pyramid that the other copies ask. A pass of two views draws every copy, since the copies of a pass follow the arguments of its draws alone.
void Renderer3D::State::cullCopies(View& view) {
    InstanceCulling3D& culling = views[view.leader].stream.culling;
    if (culling.getTasks().empty()) {
        return;
    }

    composer.pushDebugGroup("haylen-culling3d");

    if (culling.has(InstanceCulling3D::Test::Planes)) {
        stats.testedCopies += culling.dispatch(device, composer, {.test = InstanceCulling3D::Test::Planes, .pipeline = getCullingPipeline(CullingProgram::Frustum), .castsOnly = getViews(view) == 2});
    }

    if (culling.has(InstanceCulling3D::Test::Occluders)) {
        drawPyramid(view);
        stats.testedCopies += culling.dispatch(device, composer, {.test = InstanceCulling3D::Test::Occluders, .pipeline = getCullingPipeline(CullingProgram::Occlusion), .pyramid = view.pyramid.getLevels().getGpuBuffer()});
    }

    composer.popDebugGroup();
}

// The occluders draw their depth through the caster variants of their surface shaders with the projection of the view, whose jitter their copies draw through too.
void Renderer3D::State::drawPyramid(View& view) {
    view.pyramid.prepare(device, view.width, view.height, deviceSupport.getDepthFormat(), depth.reversedDepth);
    const gpu::Device::DepthStencilAttachment attachment{.image = view.pyramid.getImage(), .depthLoad = gpu::Device::Load::Clear, .depthStore = gpu::Device::Store::Store, .clearDepth = depth.reversedDepth ? 0.0F : 1.0F};
    composer.beginPass({.depthStencil = attachment, .label = "haylen-occluders3d-pass"});
    ++stats.passes;
    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    device.getGpu().applyViewport(pixels);
    device.getGpu().applyScissor(pixels);
    CasterPass pass{.format = deviceSupport.getDepthFormat(), .samples = 1, .label = "haylen-occluders3d", .view = &view, .stream = &view.stream, .viewBlock = view.block, .instances = view.world->getInstances()};
    pass.viewBlock.viewProjection = view.viewProjection.values;
    for (const Draw& draw : view.occluderDraws) {
        drawCaster(pass, draw);
    }

    composer.endPass();
    view.pyramid.build(device, composer, {.first = getCullingPipeline(CullingProgram::FirstLevel), .later = getCullingPipeline(CullingProgram::Level)});
}

// The skinned and morphed casters of every world that the frame draws bend before the first shadow map. While `preskin3d` compiles, the casters that it bends wait with it and stay listed for the next frame.
void Renderer3D::State::preskinCasters() {
    bendsCasters = bendsCasters || std::ranges::any_of(buffers, [](const WorldBuffer& buffer) { return buffer.drawn && buffer.deformations.getPositions().isValid(); });
    preskinned = preskinProgram && bendsCasters && preskinProgram->isReady(device);
    if (!preskinned) {
        return;
    }

    const gpu::Device::Pipeline pipeline = preskinProgram->getPipeline(device);
    for (WorldBuffer& buffer : buffers) {
        if (buffer.drawn) {
            buffer.deformations.preskin(device, composer, pipeline);
        }
    }
}

// The tiles of spot and point lights draw before the first view reads the atlas, and each view then draws the cascades of its sun: a cascade of depths clears to the farthest depth and takes its casters in a pass that keeps the other tiles, or clears the whole atlas when the cache holds no tile, a cascade of moments draws its moments, blurs them into its tile of the atlas of the moments and draws its part of the transmittance map while its moments wait in the images of its side, and then the transparent casters of the cascades of depths draw their parts of the transmittance map, whose caustics read the depths of the cascades. The views of a group camera read the cascades that the view leading them drew, while the atlas still holds them.
void Renderer3D::State::drawShadows(View& view) {
    drawLocalShadows();
    const View& leader = views[view.leader];
    const ShadowPlanner3D::Plan& plan = leader.shadows;
    if (plan.cascadeCount == 0 || shadowsHeld == view.leader + 1) {
        return;
    }

    shadowsHeld = view.leader + 1;
    const std::size_t waited = stats.waitingDraws;
    drawCascades(leader);
    cascadesWait = stats.waitingDraws > waited;
}

void Renderer3D::State::drawCascades(const View& leader) {
    const ShadowPlanner3D::Plan& plan = leader.shadows;
    if (isMoments(plan.cascades[0].filter)) {
        for (std::size_t cascade = 0; cascade < plan.cascadeCount; ++cascade) {
            drawMoments(plan.cascades[cascade], leader.casters[cascade], leader, leader.stream);
            drawMomentsTransmittance(plan.cascades[cascade], leader.transparentCasters[cascade], leader, leader.stream);
            ++stats.shadowTiles;
        }

        return;
    }

    const bool keeps = !shadowCache.getEntries().empty();
    const gpu::Device::DepthStencilAttachment atlas{.image = shadowAtlas.getResource()->getImage(), .depthLoad = keeps ? gpu::Device::Load::Keep : gpu::Device::Load::Clear, .depthStore = gpu::Device::Store::Store, .clearDepth = depth.reversedDepth ? 0.0F : 1.0F};
    composer.beginPass({.depthStencil = atlas, .label = "haylen-shadows3d-pass"});
    ++stats.passes;
    for (std::size_t cascade = 0; cascade < plan.cascadeCount; ++cascade) {
        if (keeps) {
            clearTile(plan.cascades[cascade].pixels);
        }

        drawCasters(plan.cascades[cascade], leader.casters[cascade], leader, leader.stream, false);
        ++stats.shadowTiles;
    }

    composer.endPass();
    drawCascadeTransmittance(leader);
}

// The cascades with transparent casters draw their parts of the transmittance map in one pass that keeps the tiles of spot and point lights there.
void Renderer3D::State::drawCascadeTransmittance(const View& leader) {
    const ShadowPlanner3D::Plan& plan = leader.shadows;
    const bool transparent = std::ranges::any_of(std::span(plan.cascades.data(), plan.cascadeCount), [](const ShadowPlanner3D::Tile& tile) { return !tile.transparent.empty(); });
    if (!transparent) {
        return;
    }

    const gpu::Device::ColorAttachment color{.image = lightLayers.getImage(), .layer = LightLayers3D::kTransmittanceLayer, .load = gpu::Device::Load::Keep, .store = gpu::Device::Store::Store};
    composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-transmittance3d-pass"});
    ++stats.passes;
    for (std::size_t cascade = 0; cascade < plan.cascadeCount; ++cascade) {
        if (!plan.cascades[cascade].transparent.empty()) {
            drawTransmittance(plan.cascades[cascade], leader.transparentCasters[cascade], leader, leader.stream);
        }
    }

    composer.endPass();
}

// A view whose destination is a render target with a depth attachment that outlives its passes writes the depth of its opaque and masked surfaces there, in its area and its scissor, through the caster variants of their surface shaders with the projection of its camera without the jitter of its antialiasing, so later passes and draws read the depth of what the target shows. The first view of the frame that writes into the target clears its depth, the nearest surface of the views that cover a pixel keeps its depth there, and a target with several samples resolves its depth into its depth texture after each view. A surface whose shader draws no depth alone, such as a sky, leaves none there.
void Renderer3D::State::drawTargetDepth(const View& view) {
    if (!view.depthTarget.isValid()) {
        return;
    }

    const graphics::RenderTarget& target = view.depthTarget;
    const graphics::RenderTarget::Options& options = target.getOptions();
    const bool first = std::ranges::find(depthTargets, target) == depthTargets.end();
    if (first) {
        depthTargets.push_back(target);
    }

    gpu::Device::DepthStencilAttachment attachment{.image = target.getDepthAttachment(), .depthLoad = first ? gpu::Device::Load::Clear : gpu::Device::Load::Keep, .depthStore = gpu::Device::Store::Store, .clearDepth = depth.reversedDepth ? 0.0F : 1.0F};
    if (options.samples > 1 && options.depthTexture) {
        attachment.resolve = target.getDepthTexture().getResource()->getImage();
        attachment.resolveMode = options.depthResolve;
    }

    composer.beginPass({.depthStencil = attachment, .label = "haylen-depth3d-pass"});
    ++stats.passes;
    const math::Rect2D clip = view.scissor.intersection({0.0F, 0.0F, target.getSize().x, target.getSize().y});
    if (clip.isEmpty()) {
        composer.endPass();
        return;
    }

    gpu::Device& gpu = device.getGpu();
    gpu.applyViewport(view.area);
    gpu.applyScissor(clip);
    CasterPass pass{.format = *options.depthFormat, .samples = options.samples, .label = "haylen-depth3d", .view = &view, .stream = &getStream(view), .viewBlock = view.block, .instances = view.world->getInstances()};
    pass.viewBlock.viewProjection = (view.steadyProjection * view.viewMatrix).values;
    const math::Vec4 along = view.viewMatrix.getRow(2);
    float nearest = std::numeric_limits<float>::max();
    float farthest = 0.0F;
    for (const Draw& draw : view.draws) {
        const Material3D& material = getDrawMaterial(view, pass.instances, draw);
        if (getDrawQueue(draw) > Queue::Mask) {
            break;
        }

        if (!writesDepth(material.getOptions()) || !material.hasCaster()) {
            continue;
        }

        drawCaster(pass, draw);
        for (std::uint32_t member = 0; member < draw.copies; ++member) {
            const std::uint32_t place = draw.copies > 1 ? pass.stream->runPlaces[draw.first + member] : draw.place;
            const math::Sphere3D& bounds = pass.instances.bounds[place];
            const float distance = -(along.x * bounds.center.x + along.y * bounds.center.y + along.z * bounds.center.z + along.w);
            nearest = std::min(nearest, std::max(distance - bounds.radius, 0.0F));
            farthest = std::max(farthest, distance + bounds.radius);
        }
    }

    composer.endPass();
    recordTargetDepth(view, target, first, nearest, farthest);
}

// The first view of a frame into a target replaces what the frame before recorded, and the later ones widen the distances that the record spans. The records of targets that no longer exist leave.
void Renderer3D::State::recordTargetDepth(const View& view, const graphics::RenderTarget& target, bool first, float nearest, float farthest) {
    std::erase_if(targetDepthRecords, [](const TargetDepth& record) { return record.target.expired(); });
    auto found = std::ranges::find_if(targetDepthRecords, [&](const TargetDepth& record) { return record.target.lock() == target.getResource(); });
    if (found == targetDepthRecords.end()) {
        targetDepthRecords.push_back({.target = target.getResource()});
        found = std::prev(targetDepthRecords.end());
    }

    TargetDepth& record = *found;
    record.reconstruction = makeReconstruction(view);
    if (first) {
        record.nearest = nearest;
        record.farthest = farthest;
        return;
    }

    record.nearest = std::min(record.nearest, nearest);
    record.farthest = std::max(record.farthest, farthest);
}

// A target keeps its depth from one pass to the next where it has a depth attachment and is not memoryless.
bool Renderer3D::State::keepsDepth(const graphics::RenderTarget& target) noexcept {
    return target.getOptions().depthFormat.has_value() && !target.getOptions().memoryless;
}

// Whether every caster of the tile at the index drew since the count of the waiting draws was `before`. The casters that wait in a tile that only a preparation reads hold that preparation alone, so their count leaves the frame.
bool Renderer3D::State::keepsTile(std::size_t index, std::size_t before) {
    if (stats.waitingDraws == before) {
        return true;
    }

    if (views[localViews[index]].prepares) {
        preparedShadowsWait = true;
        stats.waitingDraws = before;
    }

    return false;
}

// The tiles of the cache that changed since they last drew draw once in a frame, before the first view reads the atlas, through the first view of their world, with the runs of their casters in the stream of the shadows of the world: the tiles of depths in one pass that keeps the others, the tiles of moments one by one, each with its part of the transmittance map while its moments wait in the images of its side, and then the parts of the transmittance map of the other tiles with transparent casters, whose caustics read the depths of their tiles.
void Renderer3D::State::drawLocalShadows() {
    if (localDrawn) {
        return;
    }

    localDrawn = true;
    const std::size_t waited = stats.waitingDraws;
    const std::span<const ShadowCache3D::Entry> entries = shadowCache.getEntries();
    const bool depths = std::ranges::any_of(entries, [](const ShadowCache3D::Entry& entry) { return entry.isDirty() && !isMoments(entry.tile.filter); });
    if (depths) {
        const gpu::Device::DepthStencilAttachment atlas{.image = shadowAtlas.getResource()->getImage(), .depthLoad = gpu::Device::Load::Keep, .depthStore = gpu::Device::Store::Store};
        composer.beginPass({.depthStencil = atlas, .label = "haylen-shadows3d-tiles-pass"});
        ++stats.passes;
        for (std::size_t index = 0; index < entries.size(); ++index) {
            const ShadowCache3D::Entry& entry = entries[index];
            if (!entry.isDirty() || isMoments(entry.tile.filter)) {
                continue;
            }

            const std::size_t before = stats.waitingDraws;
            clearTile(entry.tile.pixels);
            drawCasters(entry.tile, localCasters[index], views[localViews[index]], buffers[entry.buffer].shadowStream, false);
            localComplete[index] = keepsTile(index, before) ? 1U : 0U;
            ++stats.shadowTiles;
        }

        composer.endPass();
    }

    for (std::size_t index = 0; index < entries.size(); ++index) {
        const ShadowCache3D::Entry& entry = entries[index];
        if (entry.isDirty() && isMoments(entry.tile.filter)) {
            const std::size_t before = stats.waitingDraws;
            drawMoments(entry.tile, localCasters[index], views[localViews[index]], buffers[entry.buffer].shadowStream);
            drawMomentsTransmittance(entry.tile, localTransparent[index], views[localViews[index]], buffers[entry.buffer].shadowStream);
            localComplete[index] = keepsTile(index, before) ? 1U : 0U;
            ++stats.shadowTiles;
        }
    }

    const bool transparent = std::ranges::any_of(entries, [](const ShadowCache3D::Entry& entry) { return entry.isDirty() && !isMoments(entry.tile.filter) && !entry.tile.transparent.empty(); });
    if (transparent) {
        const gpu::Device::ColorAttachment color{.image = lightLayers.getImage(), .layer = LightLayers3D::kTransmittanceLayer, .load = gpu::Device::Load::Keep, .store = gpu::Device::Store::Store};
        composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-transmittance3d-tiles-pass"});
        ++stats.passes;
        for (std::size_t index = 0; index < entries.size(); ++index) {
            const ShadowCache3D::Entry& entry = entries[index];
            if (entry.isDirty() && !isMoments(entry.tile.filter) && !entry.tile.transparent.empty()) {
                const std::size_t before = stats.waitingDraws;
                drawTransmittance(entry.tile, localTransparent[index], views[localViews[index]], buffers[entry.buffer].shadowStream);
                localComplete[index] = keepsTile(index, before) && localComplete[index] != 0 ? 1U : 0U;
            }
        }

        composer.endPass();
    }

    // A tile whose casters waited for their pipelines, in the atlas or in the transmittance map, stays as it was, so the next frame draws it again.
    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (entries[index].isDirty() && localComplete[index] != 0) {
            shadowCache.markDrawn(index);
        }
    }

    localShadowsWait = stats.waitingDraws > waited;
}

// A tile of the atlas clears to the farthest depth through one triangle over it that writes that depth everywhere, since its pass keeps the other tiles.
void Renderer3D::State::clearTile(const math::Rect2D& pixels) {
    gpu::Device& gpu = device.getGpu();
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    gpu.applyPipeline(getTilesPipeline(false));
    gpu.applyBindings({});
    const ClearBlock block{.depth = {math::Mat4::getDepthEnds(depth.depthRange, depth.reversedDepth).second, 0.0F, 0.0F, 0.0F}};
    gpu.applyUniforms(kTilesBlock, std::as_bytes(std::span(&block, 1)));
    gpu.draw(0, 3, 1);
    ++stats.drawCalls;
}

// Draws the casters of a tile with the projection of its light, into its tile of the atlas, or into the image of the moments of its side, where the casters write the moments of their depths.
void Renderer3D::State::drawCasters(const ShadowPlanner3D::Tile& tile, std::span<const Draw> casters, const View& view, const Stream& stream, bool moments) {
    gpu::Device& gpu = device.getGpu();
    const float side = planner.getLayerPixels(tile.pixels).width;
    const math::Rect2D pixels = moments ? math::Rect2D{0.0F, 0.0F, side, side} : tile.pixels;
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);

    CasterPass pass{.format = *deviceSupport.getShadowFormat(), .samples = 1, .label = "haylen-shadow3d", .view = &view, .stream = &stream, .viewBlock = view.block, .instances = view.world->getInstances(), .alphaNoise = std::max(view.alphaNoise, 0.0F), .shadows = true};
    pass.viewBlock.viewProjection = tile.viewProjection.values;
    if (moments) {
        const float exponential = tile.filter == lighting3d::Light3D::ShadowFilter::Evsm ? 1.0F : 0.0F;
        pass.moments = MomentsBlock{.light = tile.momentsLight, .settings = {exponential, depth.reversedDepth ? 1.0F : 0.0F, 0.0F, 0.0F}};
    }

    for (const Draw& caster : casters) {
        drawCaster(pass, caster);
    }
}

// The transparent casters of a tile draw into its part of the transmittance map, at its pixels there, which clears to white and the farthest depth first: each multiplies the colors there by the light it lets through and keeps the depth of the nearest one.
void Renderer3D::State::drawTransmittance(const ShadowPlanner3D::Tile& tile, std::span<const Draw> casters, const View& view, const Stream& stream) {
    gpu::Device& gpu = device.getGpu();
    const math::Rect2D pixels = planner.getLayerPixels(tile.pixels);
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    gpu.applyPipeline(getWhitePipeline());
    gpu.applyBindings({});
    const ClearBlock block{.depth = {math::Mat4::getDepthEnds(depth.depthRange, depth.reversedDepth).second, 0.0F, 0.0F, 0.0F}};
    gpu.applyUniforms(kTilesBlock, std::as_bytes(std::span(&block, 1)));
    gpu.draw(0, 3, 1);
    ++stats.drawCalls;

    CasterPass pass{.format = kTransmittanceFormat, .samples = 1, .label = "haylen-transmittance3d", .view = &view, .stream = &stream, .viewBlock = view.block, .instances = view.world->getInstances(), .shadows = true, .transmittance = true};
    pass.viewBlock.viewProjection = tile.viewProjection.values;

    // The caustics of the modern tier read the depths of the tile, or the first moment of a tile of a variance filter, which its moments still hold unblurred in the images of its side.
    if (deviceSupport.getTier() == Tier3D::Modern) {
        pass.caustics = makeCausticsBlock(tile);
        pass.causticsMoments = isMoments(tile.filter) ? getMomentsScratch(static_cast<int>(pixels.width)).moments.get() : blackTexel.get();
    }

    for (const Draw& caster : casters) {
        drawCaster(pass, caster);
    }
}

// The parts of the transmittance map of a tile of a variance filter draw in a pass of their own right after its moments, which the next tile of its side draws over.
void Renderer3D::State::drawMomentsTransmittance(const ShadowPlanner3D::Tile& tile, std::span<const Draw> casters, const View& view, const Stream& stream) {
    if (tile.transparent.empty()) {
        return;
    }

    const gpu::Device::ColorAttachment color{.image = lightLayers.getImage(), .layer = LightLayers3D::kTransmittanceLayer, .load = gpu::Device::Load::Keep, .store = gpu::Device::Store::Store};
    composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-transmittance3d-moments-pass"});
    ++stats.passes;
    drawTransmittance(tile, casters, view, stream);
    composer.endPass();
}

// The block of the caustics of a tile: its projection, the matrix that takes a place of the tile with a depth that the atlas keeps back to the world, the depths of the near and far planes of the tile in the atlas, which keeps depths from 0 to 1 whatever the range of depth of the device, with the texels of the atlas along a texel of the transmittance map, the light of its moments, and where the depths behind its casters come from: 0 for the atlas, or 1 and 2 for the first moment of the variance and the exponential variance filters, with the first pixel of the tile in the transmittance map, which its moments lie at the start of their images from.
Renderer3D::State::CausticsBlock Renderer3D::State::makeCausticsBlock(const ShadowPlanner3D::Tile& tile) const {
    const math::Mat4 world = tile.viewProjection.getInverse() * math::Mat4::depthRangeConversion(math::Mat4::DepthRange::ZeroToOne, depth.depthRange);
    const math::Rect2D pixels = planner.getLayerPixels(tile.pixels);
    const float nearDepth = depth.reversedDepth ? 1.0F : 0.0F;
    const float source = !isMoments(tile.filter) ? 0.0F : (tile.filter == lighting3d::Light3D::ShadowFilter::Evsm ? 2.0F : 1.0F);
    return {.clip = tile.viewProjection.values, .world = world.values, .depths = {nearDepth, 1.0F - nearDepth, planner.getLayerRatio(), 0.0F}, .light = tile.momentsLight, .source = {source, 0.0F, pixels.x, pixels.y}};
}

// A transparent caster focuses caustics where its material asks for them and its volume bends the light, which a thin wall or a thickness of 0 does not.
bool Renderer3D::State::focusesCaustics(const Material3D& material) noexcept {
    const Material3D::Options& options = material.getOptions();
    return options.caustics && options.transmission > 0.0F && options.refraction != Material3D::Refraction::Thin && options.thickness > 0.0F;
}

// A skinned or morphed caster of depth takes the positions that a compute program bent, while a caster whose hooks read its normals or tangents, a transparent caster and a caster of the two eyes of a pass of two views bend their vertices themselves.
bool Renderer3D::State::takesPreskinned(std::uint32_t casterBits) noexcept {
    constexpr std::uint32_t kDeformed = ShadowPlanner3D::kSkinBit | ShadowPlanner3D::kMorphBit;
    constexpr std::uint32_t kBendsItself = ShadowPlanner3D::kNormalBit | ShadowPlanner3D::kTangentBit | ShadowPlanner3D::kTransmittanceBit | ShadowPlanner3D::kCausticsBit | ShadowPlanner3D::kStereoBit;
    return (casterBits & kDeformed) != 0 && (casterBits & kBendsItself) == 0;
}

// The bits of the program that draws a surface into the depths, the moments, the transmittance or the planar shadow of a pass of casters. A cut opens the mesh, so a clipped caster of a shadow casts from both of its faces unless its material names them, and the light that enters the opening finds the far wall.
std::uint32_t Renderer3D::State::getCasterBits(const CasterPass& pass, const Mesh3D& mesh, const Material3D& material, bool clips) const noexcept {
    std::uint32_t bits = ShadowPlanner3D::getCasterBits(mesh, material, pass.shadows, pass.transmittance);
    bits |= pass.moments ? ShadowPlanner3D::kMomentsBit : 0U;
    bits |= pass.planar ? ShadowPlanner3D::kPlanarBit : 0U;
    bits |= pass.stereoBlock ? ShadowPlanner3D::kStereoBit : 0U;
    if (pass.caustics && focusesCaustics(material)) {
        bits |= ShadowPlanner3D::kCausticsBit | (mesh.has(MeshData3D::Semantic::Normal) ? ShadowPlanner3D::kNormalBit : 0U);
    }

    if (clips && !pass.transmittance) {
        const bool opens = pass.shadows && material.getOptions().shadowFaces == Material3D::ShadowFaces::Auto;
        bits |= ShadowPlanner3D::kMaskBit | (opens ? ShadowPlanner3D::kDoubleSidedBit : 0U);
    }

    return pass.shadows && preskinProgram && takesPreskinned(bits) ? bits | ShadowPlanner3D::kPreskinnedBit : bits;
}

// Starts the pipelines of a caster, whole and clipped where its material or its clip group cuts its shadows, and counts each one while it compiles, without a draw, so a preparation touches no shadow that the views show.
void Renderer3D::State::prepareCaster(const CasterPass& pass, const Draw& caster) {
    const Mesh3D& mesh = pass.instances.meshes[caster.place];
    const MeshData3D::Submesh& submesh = mesh.getSubmeshes(caster.level)[caster.submesh];
    if (!getIndexRange(mesh, submesh)) {
        return;
    }

    const Material3D& material = getMaterial(pass.instances.materials[caster.place], submesh.material);
    const bool clipped = pass.shadows && ClipOwners3D::ofShadow(pass.instances, caster.place, material).cuts();
    for (const bool clips : {false, true}) {
        if (clips && !clipped) {
            continue;
        }

        const std::uint32_t bits = getCasterBits(pass, mesh, material, clips);
        static_cast<void>(waitsForCaster(getCasterPipeline(getSurfaceShader(material), bits | getDrawBits(caster, mesh), mesh, pass.format, pass.samples, pass.label), bits));
    }
}

// The casters of a world that prepares compile for every kind of shadow map that its lights in sight draw, wherever the casters stand, and for the depth of the occluders of a view that hides copies, with the programs that cull them.
void Renderer3D::State::prepareCasters(const View& view) {
    bool depths = false;
    bool moments = false;
    const auto take = [&](lighting3d::Light3D::ShadowFilter filter) { (isMoments(filter) ? moments : depths) = true; };
    for (std::size_t cascade = 0; cascade < view.shadows.cascadeCount; ++cascade) {
        take(view.shadows.cascades[cascade].filter);
    }

    for (const ShadowPlanner3D::Request& request : view.shadows.requests) {
        take(planner.getFilter(view.shadows.quality.resolve(view.world->getLights()[request.light]).filter));
    }

    const bool hides = !cullingPrograms.empty() && hidesCopies(view);
    if (!cullingPrograms.empty()) {
        const bool planes = isCullingReady(InstanceCulling3D::Test::Planes);
        const bool occluders = !hides || isCullingReady(InstanceCulling3D::Test::Occluders);
        stats.waitingDraws += planes && occluders ? 0U : 1U;
    }

    const RenderWorld3D::Instances instances = view.world->getInstances();
    CasterPass shadow{.label = "haylen-shadow3d", .view = &view, .viewBlock = view.block, .instances = instances, .shadows = true};
    CasterPass transmittance{.format = kTransmittanceFormat, .label = "haylen-transmittance3d", .view = &view, .viewBlock = view.block, .instances = instances, .shadows = true, .transmittance = true};
    const CasterPass occluder{.format = deviceSupport.getDepthFormat(), .label = "haylen-occluders3d", .view = &view, .viewBlock = view.block, .instances = instances};
    shadow.format = deviceSupport.getShadowFormat().value_or(shadow.format);
    if (deviceSupport.getTier() == Tier3D::Modern) {
        transmittance.caustics = CausticsBlock{};
    }

    for (const PreparedInstance& prepared : view.prepared) {
        const std::span<const MeshData3D::Submesh> submeshes = instances.meshes[prepared.place].getSubmeshes(prepared.level);
        for (std::uint32_t submesh = 0; submesh < submeshes.size(); ++submesh) {
            const Material3D& material = getMaterial(instances.materials[prepared.place], submeshes[submesh].material);
            const ShadowPlanner3D::Cast cast = instances.castsShadows[prepared.place] != 0 ? planner.getCast(material) : ShadowPlanner3D::Cast::None;
            for (const bool mirrored : {false, true}) {
                if (instances.getCopyCount(prepared.place, mirrored) == 0) {
                    continue;
                }

                const Draw caster{.key = mirrored ? ShadowPlanner3D::kMirroredKey : 0U, .place = prepared.place, .submesh = submesh, .level = prepared.level};
                if (cast == ShadowPlanner3D::Cast::Transmittance && (depths || moments)) {
                    prepareCaster(transmittance, caster);
                }

                if (cast == ShadowPlanner3D::Cast::Depth && depths) {
                    shadow.moments.reset();
                    prepareCaster(shadow, caster);
                }

                if (cast == ShadowPlanner3D::Cast::Depth && moments) {
                    shadow.moments = MomentsBlock{};
                    prepareCaster(shadow, caster);
                }

                if (hides && getDrawQueue(material) == Queue::Opaque && !isUntoned(material) && material.hasCaster() && writesDepth(material.getOptions())) {
                    prepareCaster(occluder, caster);
                }
            }
        }
    }
}

// Draws a submesh of an instance, or a run of instances, with the caster variant of its surface shader, which writes its depth, and the moments of its depth for a pass of moments. A masked or hashed caster reads the alpha of its material. A hashed one casts a shadow against the noise of the texels of the atlas, which spreads its thresholds evenly over every few texels, so the filter of the shadows gathers them into the share of its alpha, and the noise turns with the frames of a view whose antialiasing gathers them, which gathers the shadows of the turns too. A hashed caster of the depth of a target casts against noise that stays on its surface. A skinned or morphed caster bends as its surface does, and reads the positions that a compute program bent for a shadow map, where the device bends them.
void Renderer3D::State::drawCaster(CasterPass& pass, const Draw& caster) {
    const bool joins = !pass.stereoBlock;
    if (joins && caster.follows) {
        return;
    }

    gpu::Device& gpu = device.getGpu();
    const Mesh3D& mesh = pass.instances.meshes[caster.place];
    const MeshData3D::Submesh& submesh = mesh.getSubmeshes(caster.level)[caster.submesh];
    const Material3D& material = getMaterial(pass.instances.materials[caster.place], submesh.material);
    const std::uint32_t bits = getCasterBits(pass, mesh, material, caster.clips != 0);
    const bool focuses = (bits & ShadowPlanner3D::kCausticsBit) != 0;
    const bool bent = (bits & ShadowPlanner3D::kPreskinnedBit) != 0;
    const std::optional<IndexRange> range = getIndexRange(mesh, submesh);
    if (!range) {
        return;
    }

    const gpu::Device::Pipeline pipeline = getCasterPipeline(getSurfaceShader(material), bits | getDrawBits(caster, mesh), mesh, pass.format, pass.samples, pass.label);
    if (pipeline != pass.applied.pipeline) {
        if (waitsForCaster(pipeline, bits)) {
            return;
        }

        gpu.applyPipeline(pipeline);
        if (pass.stereoBlock) {
            gpu.applyUniforms(kViewBlock, std::as_bytes(std::span(&*pass.stereoBlock, 1)));
        } else {
            gpu.applyUniforms(kViewBlock, std::as_bytes(std::span(&pass.viewBlock, 1)));
        }

        if (pass.moments) {
            gpu.applyUniforms(kCasterMomentsBlock, std::as_bytes(std::span(&*pass.moments, 1)));
        }

        if (focuses) {
            gpu.applyUniforms(kCasterCausticsBlock, std::as_bytes(std::span(&*pass.caustics, 1)));
        }

        pass.applied = {.pipeline = pipeline};
    }

    gpu::Device::Bindings bindings;
    const int copies = bindMesh(bindings, mesh, material, buffers[pass.view->buffer], *pass.stream, caster, pass.instances, joins);
    const Material3D::Options& options = material.getOptions();
    if (material.hasShader()) {
        bindMaterialTextures(bindings, material);
    } else if ((bits & (ShadowPlanner3D::kTextureBit | ShadowPlanner3D::kProjectedBit)) != 0) {
        bindTexture(bindings, 0, options.baseColorTexture);
    }

    if ((bits & ShadowPlanner3D::kExtensionsBit) != 0) {
        bindMaps(bindings, material);
    }

    if (bent) {
        bindings.storageBuffers[Deformations3D::kPositionsStorage] = buffers[pass.view->buffer].deformations.getPositions().getGpuBuffer();
    }

    if (focuses) {
        bindings.textures[kShadowDepthsSlot] = shadowAtlas.getResource()->getImage();
        bindings.textures[kCausticsMomentsSlot] = pass.causticsMoments;
        bindings.samplers[kNearestSamplerSlot] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    }

    if (bindings != pass.applied.bindings) {
        gpu.applyBindings(bindings);
        pass.applied.bindings = bindings;
    }

    if (pass.applied.material != &material || pass.applied.version != material.getVersion() || pass.applied.clips != caster.clips) {
        const AlphaDraw alpha = getCasterAlphaDraw(options, pass.transmittance);
        const ClipOwners3D owners = pass.shadows ? ClipOwners3D::ofShadow(pass.instances, caster.place, material) : ClipOwners3D::ofSurface(&getSightCamera(*pass.view), pass.instances, caster.place, material);
        const ClipPlanes3D clip = caster.clips != 0 ? owners.gather() : ClipPlanes3D{};
        applyMaterial(pipeline, material, alpha, pass.alphaNoise, *pass.view, pass.viewBlock.viewProjection, clip, {}, {kEveryLayer, true}, pass.ray);
        pass.applied.material = &material;
        pass.applied.version = material.getVersion();
        pass.applied.clips = caster.clips;
    }

    const std::size_t instances = drawRange(*pass.stream, caster, *range, copies, joins);
    stats.shadowCasters += pass.shadows ? instances : 0U;
}

// The moments of a tile draw at its side in the layers of the light into the images of that side, which clear to the moments of the farthest depth, blur across into the second image and blur down into the tile of the atlas of the moments, whose pass keeps the other tiles. The blur down reads its pixels from the first pixel of the tile in the rows of the device, which count from the top of the image or from its bottom.
void Renderer3D::State::drawMoments(const ShadowPlanner3D::Tile& tile, std::span<const Draw> casters, const View& view, const Stream& stream) {
    const math::Rect2D placed = planner.getLayerPixels(tile.pixels);
    const int side = static_cast<int>(placed.width);
    const MomentsScratch& scratch = getMomentsScratch(side);
    const bool exponential = tile.filter == lighting3d::Light3D::ShadowFilter::Evsm;
    const float positive = std::exp(kEvsmExponent);
    const float negative = std::exp(-kEvsmExponent);
    const math::Color farthest = exponential ? math::Color{positive, positive * positive, -negative, negative * negative} : math::Color{1.0F, 1.0F, 0.0F, 0.0F};
    const gpu::Device::ColorAttachment color{.image = scratch.moments.get(), .load = gpu::Device::Load::Clear, .store = gpu::Device::Store::Store, .clear = farthest};
    const gpu::Device::DepthStencilAttachment casterDepth{.image = scratch.depth.get(), .depthLoad = gpu::Device::Load::Clear, .depthStore = gpu::Device::Store::Discard, .clearDepth = depth.reversedDepth ? 0.0F : 1.0F};
    composer.beginPass({.colors = std::span(&color, 1), .depthStencil = casterDepth, .label = "haylen-moments3d-pass"});
    ++stats.passes;
    drawCasters(tile, casters, view, stream, true);
    composer.endPass();

    const auto size = static_cast<float>(side);
    blurMoments(scratch.moments.get(), scratch.blurred.get(), 0, {0.0F, 0.0F, size, size}, {1.0F, 0.0F, tile.blur, exponential ? 0.0F : 1.0F}, {0.0F, 0.0F});
    blurMoments(scratch.blurred.get(), lightLayers.getImage(), LightLayers3D::kMomentsLayer, placed, {0.0F, 1.0F, tile.blur, exponential ? 0.0F : 1.0F}, {placed.x, placed.y});
}

// One pass of the blur writes the pixels of the destination at its layer, keeping the rest of the layers over the atlas, and each pixel reads the pixels of the source around its place past the first pixel of the destination. The settings hold the step between lookups, the radius and 1 for the moments of the variance filter, whose two parts of each moment the blur adds and splits again.
void Renderer3D::State::blurMoments(gpu::Device::Image source, gpu::Device::Image destination, int layer, const math::Rect2D& pixels, const std::array<float, 4>& settings, std::array<float, 2> origin) {
    gpu::Device& gpu = device.getGpu();
    const bool atlas = destination == lightLayers.getImage();
    const gpu::Device::ColorAttachment color{.image = destination, .layer = layer, .load = atlas ? gpu::Device::Load::Keep : gpu::Device::Load::DontCare, .store = gpu::Device::Store::Store};
    composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-moments3d-blur-pass"});
    ++stats.passes;
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    gpu.applyPipeline(getTilesPipeline(true));

    gpu::Device::Bindings bindings;
    bindings.textures[0] = source;
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu.applyBindings(bindings);

    const TurnBlock turn{.turn = {kIdentity[0], kIdentity[1], kIdentity[4], kIdentity[5]}};
    const BlurBlock block{.settings = settings, .origin = {origin[0], origin[1], 0.0F, 0.0F}};
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.applyUniforms(kTilesBlock, std::as_bytes(std::span(&block, 1)));
    gpu.draw(0, 3, 1);
    ++stats.drawCalls;
    composer.endPass();
}

// Each side of a tile of moments, from the smallest one to a quarter of the layers of the light, keeps its images from its first tile on.
Renderer3D::State::MomentsScratch& Renderer3D::State::getMomentsScratch(int size) {
    const int smallest = planner.getLayerWidth() / kMomentsAcrossLayers;
    const auto place = static_cast<std::size_t>(std::countr_zero(static_cast<unsigned>(size)) - std::countr_zero(static_cast<unsigned>(smallest)));
    MomentsScratch& scratch = momentsScratch.at(place);
    if (scratch.moments.isValid()) {
        return scratch;
    }

    scratch.moments = device.makeImage({.width = size, .height = size, .format = kMomentsFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-moments3d-casters"});
    scratch.depth = device.makeImage({.width = size, .height = size, .format = *deviceSupport.getShadowFormat(), .kind = gpu::Device::ImageKind::DepthStencil, .label = "haylen-moments3d-depth"});
    scratch.blurred = device.makeImage({.width = size, .height = size, .format = kMomentsFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-moments3d-blurred"});
    return scratch;
}

// The clear of a tile writes the farthest depth through a depth test that always passes, and the blur writes the half floats of the moments.
gpu::Device::Pipeline Renderer3D::State::getTilesPipeline(bool blur) {
    const std::uint64_t key = blur ? 1U : 0U;
    if (const gpu::Device::Pipeline found = tilesShader->findPipeline(key); found.isValid()) {
        return found;
    }

    if (blur) {
        const gpu::Device::ColorTarget color{.format = kMomentsFormat};
        const graphics::Shader::Program& program = tilesShader->getProgram(device, "shadowtiles3d_blur");
        return tilesShader->keepPipeline(key, device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .label = "haylen-moments3d-blur"}));
    }

    const gpu::Device::DepthStencil depthStencil{.format = *deviceSupport.getShadowFormat(), .depthCompare = gpu::Device::CompareFunction::Always, .depthWrite = true};
    const graphics::Shader::Program& program = tilesShader->getProgram(device, "shadowtiles3d_clear");
    return tilesShader->keepPipeline(key, device.makePipeline({.program = program.program.get(), .depthStencil = depthStencil, .label = "haylen-shadows3d-clear"}));
}

// The clear of a part of the transmittance map writes white with the farthest depth, which the triangle of the clear of a tile of depths carries to its fragments.
gpu::Device::Pipeline Renderer3D::State::getWhitePipeline() {
    constexpr std::uint64_t kKey = 2U;
    if (const gpu::Device::Pipeline found = tilesShader->findPipeline(kKey); found.isValid()) {
        return found;
    }

    const gpu::Device::ColorTarget color{.format = kTransmittanceFormat};
    const graphics::Shader::Program& program = tilesShader->getProgram(device, "shadowtiles3d_white");
    return tilesShader->keepPipeline(kKey, device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .label = "haylen-transmittance3d-clear"}));
}

// A caster draws a hashed surface against its noise and a masked one against its cutoff, and a transparent caster lets through the share of the light that the alpha of a blended surface leaves uncovered.
Renderer3D::State::AlphaDraw Renderer3D::State::getCasterAlphaDraw(const Material3D::Options& options, bool transmittance) noexcept {
    if (transmittance && options.alphaMode == Material3D::AlphaMode::Blend) {
        return AlphaDraw::Blend;
    }

    return options.alphaMode == Material3D::AlphaMode::Hashed ? AlphaDraw::Hashed : AlphaDraw::Solid;
}

// The opaque and masked surfaces of a view whose camera names effects draw their normals, their roughness and their depth into its G-buffer, one sample each, with their motion where the effects read it, before the effects read them. The draws of the view sort the blended surfaces last, and the G-buffer stops at the first of them. The depth images take turns, so the depth of the frame before stays.
void Renderer3D::State::drawSurfaces(View& view) {
    if (!drawsGBuffer(view)) {
        return;
    }

    gpu::Device& gpu = device.getGpu();
    const bool moving = view.motion.isValid();
    if (moving) {
        view.depthIndex ^= 1U;
    }

    const std::array<gpu::Device::ColorAttachment, 2> colors{{
        {.image = view.surfaceNormals.get(), .load = gpu::Device::Load::Clear, .clear = math::Color::transparent()},
        {.image = view.motion.get(), .load = gpu::Device::Load::Clear, .clear = math::Color::transparent()},
    }};
    const gpu::Device::DepthStencilAttachment depthAttachment{.image = view.surfaceDepths[view.depthIndex].get(), .depthLoad = gpu::Device::Load::Clear, .depthStore = gpu::Device::Store::Store, .clearDepth = depth.reversedDepth ? 0.0F : 1.0F};
    composer.beginPass({.colors = std::span(colors.data(), moving ? 2 : 1), .depthStencil = depthAttachment, .label = "haylen-gbuffer3d-pass", .views = getViews(view)});
    ++stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    drawDepthSurfaces(view, Queue::Mask, getViewBits(view) | (moving ? kMotionBit : 0U), false);
    if (moving) {
        drawSkyMotion(view);
    }
    composer.endPass();
}

// Draws the surfaces of the draws of a view up to the last queue with the program of the G-buffer: into the G-buffer, or into the depth of the view for its depth prepass, whose pipelines write no color and which leaves out the surfaces that write no depth and those that test a stencil, which the pass of the view fills in the order of its draws. Both leave out the surfaces without tone mapping, which take no effect of the screen. The draws sort the queues in order, so the list stops at the first draw past the last queue.
void Renderer3D::State::drawDepthSurfaces(const View& view, Queue last, std::uint64_t passBits, bool prepass, bool pathsOnly) {
    const RenderWorld3D::Instances instances = view.world->getInstances();
    Applied applied;
    if (!prepass) {
        for (const Draw& draw : view.capDraws) {
            drawDepthSurface(view, draw, passBits, prepass, false, applied);
        }
    }

    for (const Draw& draw : view.draws) {
        const Material3D& material = getDrawMaterial(view, instances, draw);
        if (getDrawQueue(draw) > last) {
            break;
        }

        if ((isUntoned(material) && view.debugView == DebugView3D::None) || (prepass && (!writesDepth(material.getOptions()) || testsStencil(view, material)))) {
            continue;
        }

        if (pathsOnly && !showsPaths(view, draw, material)) {
            continue;
        }

        drawDepthSurface(view, draw, passBits, prepass, false, applied);
    }
}

void Renderer3D::State::drawDepthSurface(const View& view, const Draw& draw, std::uint64_t passBits, bool prepass, bool adds, Applied& applied) {
    const bool joins = getViews(view) == 1;
    if (joins && draw.follows) {
        return;
    }

    gpu::Device& gpu = device.getGpu();
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const Mesh3D& mesh = getDrawMesh(instances, draw);
    const MeshData3D::Submesh& submesh = mesh.getSubmeshes(draw.level)[draw.submesh];
    const Material3D& material = getDrawMaterial(view, instances, draw);
    const std::optional<IndexRange> range = getIndexRange(mesh, submesh);
    if (!range) {
        return;
    }

    std::uint64_t bits = getSurfaceBits(mesh, material, getPipelineBits(mesh, material, false, false)) | getDrawBits(draw, mesh) | getCutBits(draw) | passBits;
    if ((passBits & kMotionBit) != 0 && mesh.getDeformation().keepsMotion) {
        bits |= followMotion(view, draw, mesh, material, bits);
    }

    if (view.debugView != DebugView3D::None && !hasVariant(getSurfaceShader(material), bits & ~(kLayoutBits | kContourNormalsBit), Pass::Surfaces)) {
        noteDebugShader(view, getSurfaceShader(material), "gbuffer");
        return;
    }

    const gpu::Device::Pipeline pipeline = getSurfacePipeline(getSurfaceShader(material), bits, mesh, view, prepass, adds, getDrawState(draw, material));
    if (pipeline != applied.pipeline) {
        if (waitsForPipeline(pipeline)) {
            return;
        }

        gpu.applyPipeline(pipeline);
        applyViewBlock(view);
        applied = {.pipeline = pipeline};
        ++stats.pipelineChanges;
    }

    gpu::Device::Bindings bindings;
    const int copies = bindMesh(bindings, mesh, material, buffers[view.buffer], getStream(view), draw, instances, joins);
    bindLights(bindings, view, view.lightsBuffer);
    if (material.hasShader()) {
        bindMaterialTextures(bindings, material);
    } else if (readsBaseColor(bits)) {
        bindTexture(bindings, 0, material.getOptions().baseColorTexture);
    }

    if ((bits & kExtensionsBit) != 0) {
        bindMaps(bindings, material);
    }

    if (bindings != applied.bindings) {
        gpu.applyBindings(bindings);
        applied.bindings = bindings;
    }

    applyStencilReference(view, draw, material, applied);

    // A surface of the G-buffer cuts its alpha as one sample does, against its cutoff or the noise of hashed alpha.
    if (applied.material != &material || applied.version != material.getVersion() || applied.fade != draw.fade || applied.clips != draw.clips) {
        applyMaterial(pipeline, material, getAlphaDraw(material.getOptions(), 1), view.alphaNoise, view, view.block.viewProjection, getDrawClip(view, instances, draw, material), {}, {kEveryLayer, true}, std::nullopt, draw.fade);
        applied.material = &material;
        applied.version = material.getVersion();
        applied.fade = draw.fade;
        applied.clips = draw.clips;
    }

    if (view.cells) {
        scissorCell(view, instances, draw);
    }

    drawRange(getStream(view), draw, *range, copies, joins);
}

std::uint64_t Renderer3D::State::followMotion(const View& view, const Draw& draw, const Mesh3D& mesh, const Material3D& material, std::uint64_t bits) {
    if (std::ranges::find(followedMeshes, mesh) == followedMeshes.end()) {
        followedMeshes.push_back(mesh);
    }

    if (!mesh.hasMotion() || view.world->getInstances().batches[draw.place].written) {
        return 0;
    }

    // The substitutes of a debug view draw only where the depth of the G-buffer is their own to the bit, so both take the same variant.
    if (Substitutes3D::draws(view.debugView)) {
        return 0;
    }

    const graphics::Shader& shader = getSurfaceShader(material);
    const std::uint64_t moving = bits | kMorphBit;
    if (!hasVariant(shader, moving & ~(kLayoutBits | kContourNormalsBit), Pass::Surfaces)) {
        return 0;
    }

    const gpu::Device::Pipeline pipeline = getSurfacePipeline(shader, moving, mesh, view, false, false, RenderState::of(material.getOptions()));
    return device.getGpu().getPipelineState(pipeline) == gpu::Device::PipelineState::Compiling ? 0U : std::uint64_t{kMorphBit};
}

// The updates of the next frame note the motion of the meshes that a view followed in this one, and every other mesh stops.
void Renderer3D::State::endMotion() noexcept {
    for (const Mesh3D& mesh : followedBefore) {
        mesh.followMotion(false);
    }

    for (const Mesh3D& mesh : followedMeshes) {
        mesh.followMotion(true);
    }

    std::swap(followedBefore, followedMeshes);
    followedMeshes.clear();
}

// The outlined instances of a view draw their mask one instance at a time, each with the style of its outline, after the view culled and sorted its draws, and the view keeps the part of its image that they reach, so the search and the edge stay inside it. The mask compares its surfaces with the depth of the G-buffer, so a device that samples no depth image draws no outline.
void Renderer3D::State::collectOutlines(View& view) {
    view.outlineDraws.clear();
    view.outlineStyles.clear();
    view.outline.begin();
    if (view.world->getOutlinedCount() == 0 || view.debugView != DebugView3D::None || view.cells) {
        return;
    }

    if (!deviceSupport.samplesDepth()) {
        degradations.add(Degradation3D::Kind::Outlines, view.world->getOutlinedCount(), deviceSupport.getReason(Degradation3D::Kind::Outlines));
        return;
    }

    const RenderWorld3D::Instances instances = view.world->getInstances();
    const Stream& stream = getStream(view);
    const math::Mat4 steady = view.steadyProjection * view.viewMatrix;
    for (const Draw& draw : view.capDraws) {
        if (const std::optional<RenderWorld3D::Outline>& outline = instances.outlines[draw.place]) {
            view.outlineDraws.push_back(draw);
            view.outlineStyles.push_back(view.outline.addStyle(*outline));
        }
    }

    for (const Draw& draw : view.draws) {
        if (!coversMask(view, instances, draw)) {
            continue;
        }

        for (std::uint32_t member = 0; member < draw.copies; ++member) {
            const std::uint32_t place = draw.copies > 1 ? stream.runPlaces[draw.first + member] : draw.place;
            const std::optional<RenderWorld3D::Outline>& outline = instances.outlines[place];
            if (!outline) {
                continue;
            }

            view.outlineDraws.push_back(takeCopy(draw, instances, member, place));
            view.outlineStyles.push_back(view.outline.addStyle(*outline));
            const math::Rect2D reach = getPixelBounds(steady, instances.bounds[place], view.width, view.height);
            if (!reach.isEmpty()) {
                view.outline.addBounds(reach);
            }
        }
    }
}

// The rectangle in pixels from the top-left corner of the view that holds the box around the sphere, or the whole view when a corner of the box lies behind the camera.
math::Rect2D Renderer3D::State::getPixelBounds(const math::Mat4& viewProjection, const math::Sphere3D& sphere, int width, int height) noexcept {
    const math::Rect2D whole{0.0F, 0.0F, static_cast<float>(width), static_cast<float>(height)};
    math::Vec2 low{std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    math::Vec2 high{std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
    for (int corner = 0; corner < 8; ++corner) {
        const math::Vec3 offset{(corner & 1) != 0 ? sphere.radius : -sphere.radius, (corner & 2) != 0 ? sphere.radius : -sphere.radius, (corner & 4) != 0 ? sphere.radius : -sphere.radius};
        const math::Vec3 point = sphere.center + offset;
        const math::Vec4 clip = viewProjection * math::Vec4::fromVec3(point, 1.0F);
        if (clip.w <= 0.0F) {
            return whole;
        }

        const math::Vec2 device{clip.x / clip.w, clip.y / clip.w};
        low = {std::min(low.x, device.x), std::min(low.y, device.y)};
        high = {std::max(high.x, device.x), std::max(high.y, device.y)};
    }

    const math::Vec2 topLeft{(low.x * 0.5F + 0.5F) * whole.width, (0.5F - high.y * 0.5F) * whole.height};
    const math::Vec2 bottomRight{(high.x * 0.5F + 0.5F) * whole.width, (0.5F - low.y * 0.5F) * whole.height};
    return math::Rect2D::fromMinMax(topLeft, bottomRight).intersection(whole);
}

// The widths of outlines and contours are in points of the screen, and a view drawn at a resolution scale has fewer pixels in each of them.
float Renderer3D::State::getViewPixelsPerPoint(const View& view) const noexcept {
    return pixelsPerPoint * static_cast<float>(view.width) / static_cast<float>(view.areaWidth);
}

// A view without outlines keeps none of their images, nor does the second eye of a pair whose first eye draws the outlines of both. The mask takes the samples of the view where the device draws them in its format, so the outline meets the smoothed edge of the instance.
void Renderer3D::State::prepareOutlines(View& view) {
    if (view.outlineDraws.empty() || view.eyeLayer == 1) {
        view.outline.release();
        return;
    }

    if (!outlineShader) {
        outlineShader = shaders.get("outline3d");
    }

    const int samples = deviceSupport.drawsSamples(view.samples, SurfaceMask3D::kFormat) ? view.samples : 1;
    view.outline.prepare(device, view.width, view.height, samples, getViews(view), getMaskDepthFormat(view));
}

// The mask draws through the projection of the view without the jitter of its antialiasing, so the outline holds still while the antialiasing gathers frames, and its own depth keeps the nearest outlined surface of each sample. The first eye of a pair that draws in one pass of two views draws the mask of both eyes at once.
void Renderer3D::State::drawOutlines(View& view) {
    if (view.outlineDraws.empty()) {
        return;
    }

    gpu::Device& gpu = device.getGpu();
    const gpu::Device::ColorAttachment color = view.outline.getMask().getColorAttachment();
    composer.beginPass({.colors = std::span(&color, 1), .depthStencil = view.outline.getMask().getDepthAttachment(depth.reversedDepth ? 0.0F : 1.0F), .label = "haylen-outline3d-mask", .views = getViews(view)});
    ++stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    const MaskView mask = makeMaskView(view, false);
    Applied applied;
    for (std::size_t index = 0; index < view.outlineDraws.size(); ++index) {
        drawMaskSurface(view, mask, view.outlineDraws[index], {.value = view.outlineStyles[index]}, view.outline.getMask().getSamples(), applied);
    }

    composer.endPass();
    view.outline.search(device, composer, *outlineShader, getViewPixelsPerPoint(view));
    ++stats.passes;
    ++stats.drawCalls;
}

// The masks draw through the projections of the frame with the jitter of the antialiasing of the view or without it, for both eyes of a pair that draws in one pass of two views.
Renderer3D::State::MaskView Renderer3D::State::makeMaskView(const View& view, bool jittered) const {
    MaskView mask{.block = view.block, .eyes = {}, .stereo = false, .depth = view.surfaceDepths[view.depthIndex].get()};
    const math::Mat4& projection = jittered ? view.projection : view.steadyProjection;
    mask.block.viewProjection = (projection * view.viewMatrix).values;
    if (view.eyeLayer != 0) {
        return mask;
    }

    const View& second = views[*view.partner];
    const math::Mat4& secondProjection = jittered ? second.projection : second.steadyProjection;
    mask.eyes = view.stereoBlock;
    mask.eyes.viewProjection[0] = mask.block.viewProjection;
    mask.eyes.viewProjection[1] = (secondProjection * second.viewMatrix).values;
    mask.stereo = true;
    return mask;
}

// The draw of one instance of a run, with the shells of its material, which follow one another for each record that the draw covers.
Renderer3D::State::Draw Renderer3D::State::takeCopy(const Draw& draw, const RenderWorld3D::Instances& instances, std::uint32_t member, std::uint32_t place) {
    const std::uint32_t before = instances.batches[place].batched ? 0U : member;
    return {.key = draw.key, .place = place, .submesh = draw.submesh, .level = draw.level, .order = draw.order, .shells = draw.shells, .firstShell = draw.firstShell + before * draw.shells, .range = draw.range, .clips = draw.clips};
}

// A pick cuts a blended surface of the standard material by its alpha, which only the variants that cut a masked surface read from its textures and the colors of its mesh.
std::uint64_t Renderer3D::State::getMaskBits(const View& view, const Draw& draw, const Mesh3D& mesh, const Material3D& material, const MaskInk& ink) noexcept {
    const bool cuts = ink.texel != MaskInk::Texel::None && material.getOptions().alphaMode == Material3D::AlphaMode::Blend && !material.hasShader();
    const std::uint64_t pipelineBits = getPipelineBits(mesh, material, false, false);
    return getSurfaceBits(mesh, material, cuts && (pipelineBits & (kTextureBit | kProjectedBit | kColorBit)) != 0 ? pipelineBits | kMaskBit : pipelineBits) | getDrawBits(draw, mesh) | (draw.clips != 0 ? kMaskBit : 0U) | getViewBits(view);
}

gpu::Device::Pipeline Renderer3D::State::getMaskPipeline(const View& view, const Draw& draw, const MaskInk& ink, int samples) {
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const Mesh3D& mesh = getDrawMesh(instances, draw);
    const Material3D& material = getPartedMaterial(view, instances, draw);
    return getOutlinePipeline(getSurfaceShader(material), getMaskBits(view, draw, mesh, material, ink), mesh, samples, ink.layers, getMaskState(view, draw));
}

// The masks of a view hold a stencil beside their depth for its caps, and the image of the picks holds one on every device that has the format. The surfaces of a mask test the nearest depth, whatever their materials test.
bool Renderer3D::State::masksStencil(const View& view) const noexcept {
    return view.picks ? deviceSupport.getStencilDepthFormat().has_value() : !view.capDraws.empty() && view.debugView == DebugView3D::None;
}

gpu::Device::PixelFormat Renderer3D::State::getMaskDepthFormat(const View& view) const noexcept {
    return masksStencil(view) ? *deviceSupport.getStencilDepthFormat() : deviceSupport.getDepthFormat();
}

Renderer3D::State::RenderState Renderer3D::State::getMaskState(const View& view, const Draw& draw) const noexcept {
    RenderState render = isCap(draw) ? getCapState(draw) : RenderState{};
    render.stencilDepth = masksStencil(view);
    return render;
}

// A surface of the overlay queue draws over everything in its view, so it stays in sight in a mask wherever it lies.
void Renderer3D::State::drawMaskSurface(const View& view, const MaskView& mask, const Draw& draw, const MaskInk& ink, int samples, Applied& applied) {
    gpu::Device& gpu = device.getGpu();
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const Mesh3D& mesh = getDrawMesh(instances, draw);
    const MeshData3D::Submesh& submesh = mesh.getSubmeshes(draw.level)[draw.submesh];
    const Material3D& material = getPartedMaterial(view, instances, draw);
    std::optional<IndexRange> range = getIndexRange(mesh, submesh);
    if (!range) {
        return;
    }

    const std::uint64_t bits = getMaskBits(view, draw, mesh, material, ink);
    if (view.debugView != DebugView3D::None && !hasVariant(getSurfaceShader(material), bits & ~kLayoutBits, Pass::Outline)) {
        noteDebugShader(view, getSurfaceShader(material), "outline");
        return;
    }

    // The edges of the triangles take two indices each, six for a triangle, and a frame whose edges are still read back shows nothing.
    const bool lines = ink.layers == MaskLayers::Edges;
    const MeshEdges3D::Edges edges = lines ? meshEdges.find(mesh, frame) : MeshEdges3D::Edges{};
    if (lines && edges.indices == nullptr) {
        stats.waitingDraws += edges.waits ? 1U : 0U;
        return;
    }

    if (lines) {
        range = IndexRange{.first = (range->first - mesh.getFirstIndex()) * 2, .count = range->count * 2};
    }

    const gpu::Device::Pipeline pipeline = getOutlinePipeline(getSurfaceShader(material), bits, mesh, samples, ink.layers, getMaskState(view, draw));
    if (pipeline != applied.pipeline) {
        if (waitsForPipeline(pipeline)) {
            return;
        }

        gpu.applyPipeline(pipeline);
        gpu.applyUniforms(kViewBlock, mask.getBytes());
        applied = {.pipeline = pipeline};
        ++stats.pipelineChanges;
    }

    if (isCap(draw)) {
        applyStencilReference(0, applied);
    }

    gpu::Device::Bindings bindings;
    const int copies = bindMesh(bindings, mesh, material, buffers[view.buffer], getStream(view), draw, instances);
    if (lines) {
        bindings.indexBuffer = edges.indices->getGpuBuffer();
    }

    bindLights(bindings, view, view.lightsBuffer);
    bindings.textures[kViewDepthSlot] = mask.depth;
    bindings.samplers[kViewDepthSamplerSlot] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    if (material.hasShader()) {
        bindMaterialTextures(bindings, material);
    } else if (readsBaseColor(bits)) {
        bindTexture(bindings, 0, material.getOptions().baseColorTexture);
    }

    if ((bits & kExtensionsBit) != 0) {
        bindMaps(bindings, material);
    }

    if (bindings != applied.bindings) {
        gpu.applyBindings(bindings);
        applied.bindings = bindings;
    }

    if (applied.material != &material || applied.version != material.getVersion() || applied.ink != ink || applied.clips != draw.clips) {
        const Material3D::Options& options = material.getOptions();
        const bool numbered = ink.texel != MaskInk::Texel::None;
        const float tolerance = options.overlay ? 1.0F : Outline3D::kDepthTolerance;
        const float cut = options.alphaMode == Material3D::AlphaMode::Blend ? ink.minAlpha : 0.0F;
        applyMaterial(pipeline, material, getAlphaDraw(options, 1), view.alphaNoise, view, mask.block.viewProjection, getDrawClip(view, instances, draw, material), {ink.value, numbered ? cut : tolerance, static_cast<float>(ink.texel), 0.0F});
        applied.material = &material;
        applied.version = material.getVersion();
        applied.ink = ink;
        applied.clips = draw.clips;
    }

    drawIndices(*range, copies, getViews(view) == 1);
    countDraw(static_cast<std::size_t>(copies) * (range->count / (lines ? 6 : 3)));
}

// The pipelines of the masks live with the surface shader, one for each set of surface bits, count of samples and use of the layers, and write the share that the surface covers, the share in sight and its style. The nearest surface wins by the depth of the mask, while a sum and the edges take every surface, the edges with the highest of what the lines over a pixel write, so a line in sight covers a hidden one.
gpu::Device::Pipeline Renderer3D::State::getOutlinePipeline(const graphics::Shader& shader, std::uint64_t bits, const Mesh3D& mesh, int samples, MaskLayers layers, const RenderState& render) {
    const std::uint64_t key = getStateKey(kOutlineKey | bits | (static_cast<std::uint64_t>(samples) << 23U) | (static_cast<std::uint64_t>(layers) << kMaskLayersShift), render);
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); found.isValid()) {
        return found;
    }

    const std::string name = getVariant(shader, bits & ~kLayoutBits, Pass::Outline);
    const graphics::Shader::Program& program = shader.getProgram(device, name, (bits & kStereoBit) != 0 ? gpu::Device::kMultiviewViews : 1);
    const VertexInputs inputs = getVertexInputs(shader, name, mesh);
    gpu::Device::ColorTarget color{.format = SurfaceMask3D::kFormat};
    color.writeMask = render.marks ? gpu::Device::ColorMask::None : gpu::Device::ColorMask::All;
    gpu::Device::DepthStencil depthStencil = getDepthState(render);
    depthStencil.depthWrite = !render.marks;
    const bool lines = layers == MaskLayers::Edges;
    if (layers != MaskLayers::Nearest) {
        using Factor = gpu::Device::BlendFactor;
        const gpu::Device::BlendOperation operation = lines ? gpu::Device::BlendOperation::Maximum : gpu::Device::BlendOperation::Add;
        color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::One, .colorOperation = operation, .sourceAlpha = Factor::One, .destinationAlpha = Factor::One, .alphaOperation = operation};
        depthStencil.depthCompare = gpu::Device::CompareFunction::Always;
        depthStencil.depthWrite = false;
    }

    const bool doubleSided = lines || render.marks || ((bits >> 8U) & 1U) != 0;
    graphics::GpuObject<gpu::Device::Pipeline> made = device.makePipeline({
        .program = program.program.get(),
        .buffers = std::span(inputs.layouts.data(), inputs.bufferCount),
        .attributes = std::span(inputs.attributes.data(), inputs.attributeCount),
        .primitive = lines ? gpu::Device::Primitive::Lines : gpu::Device::Primitive::Triangles,
        .indexType = mesh.getIndexType(),
        .colors = std::span(&color, 1),
        .depthStencil = depthStencil,
        .cullMode = doubleSided ? gpu::Device::CullMode::None : gpu::Device::CullMode::Back,
        .frontFace = getFrontFace(bits),
        .sampleCount = samples,
        .compileQueue = &device.getPipelineQueue(),
        .label = "haylen-outline3d-mask",
    });
    return keepPipeline(shader, key, program, std::move(made));
}

// Effects that name the same layers and stencil share one mask, apart from the effects of the scene, whose mask follows the jitter of the frame, as their light does. A frame that draws the masks of the frame before allocates nothing.
void Renderer3D::State::collectPostMasks(View& view) {
    view.postMaskCount = 0;
    view.postMaskOfEffect.assign(view.postEntries.size(), kNoMask);
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const Stream& stream = getStream(view);
    for (std::size_t index = 0; index < view.postEntries.size(); ++index) {
        const std::optional<Camera3D::PostMask>& mask = view.postEntries[index]->mask;
        if (!mask) {
            continue;
        }

        const bool jittered = view.postEffects[index]->getStage() == PostEffect3D::Stage::Scene;
        const auto kept = std::span(view.postMasks.data(), view.postMaskCount);
        const auto same = std::ranges::find_if(kept, [&](const PostMaskPass& pass) { return pass.layers == mask->layers && pass.stencil == mask->stencil && pass.jittered == jittered; });
        if (same != kept.end()) {
            view.postMaskOfEffect[index] = static_cast<std::size_t>(same - kept.begin());
            continue;
        }

        if (view.postMaskCount == view.postMasks.size()) {
            view.postMasks.emplace_back();
        }

        PostMaskPass& pass = view.postMasks[view.postMaskCount];
        pass.layers = mask->layers;
        pass.stencil = mask->stencil;
        pass.jittered = jittered;
        pass.draws.clear();
        // clang-format off
        const auto matches = [&instances, &pass](std::uint32_t place) {
            return (instances.layers[place] & pass.layers) != 0 && (!pass.stencil || instances.stencils[place] == *pass.stencil);
        };
        // clang-format on
        for (const Draw& draw : view.capDraws) {
            if (matches(draw.place)) {
                pass.draws.push_back(draw);
            }
        }

        for (const Draw& draw : view.draws) {
            if (!coversMask(view, instances, draw)) {
                continue;
            }

            for (std::uint32_t member = 0; member < draw.copies; ++member) {
                const std::uint32_t place = draw.copies > 1 ? stream.runPlaces[draw.first + member] : draw.place;
                if (matches(place)) {
                    pass.draws.push_back(takeCopy(draw, instances, member, place));
                }
            }
        }

        view.postMaskOfEffect[index] = view.postMaskCount;
        ++view.postMaskCount;
    }
}

// Each mask takes the samples of the view where the device draws them in the format of masks, so its edges keep the antialiasing of the view, and a layer for each eye of a pair that draws in one pass of two views. The masks that the frame does not use let go of their images, as do those of the second eye of such a pair, whose first eye draws the masks of both.
void Renderer3D::State::preparePostMasks(View& view) {
    const int samples = deviceSupport.drawsSamples(view.samples, SurfaceMask3D::kFormat) ? view.samples : 1;
    for (std::size_t index = 0; index < view.postMasks.size(); ++index) {
        if (index < view.postMaskCount && view.eyeLayer != 1) {
            view.postMasks[index].mask.prepare(device, view.width, view.height, samples, getViews(view), getMaskDepthFormat(view));
        } else {
            view.postMasks[index].mask.release();
        }
    }
}

// The debug view that a view shows: the one of its camera, or else the one of every camera, in the views that people see, never in captures, picks and what the world reads.
DebugView3D Renderer3D::State::findDebugView(const Sight& sight) const noexcept {
    // A view of an impostor draws the values of its surfaces as the debug views do, the base color first.
    if (sight.impostor) {
        return DebugView3D::BaseColor;
    }

    if (sight.capture != 0 || sight.prepares || sight.picks || sight.feedsWorld) {
        return DebugView3D::None;
    }

    return sight.camera->debugView != DebugView3D::None ? sight.camera->debugView : debugView;
}

// Every debug view reads the depth and the normals of the G-buffer, the motion of its surfaces for the velocity, and the mask of the surfaces for the views that draw their layers.
void Renderer3D::State::checkDebugView(DebugView3D value) const {
    if (value == DebugView3D::None) {
        return;
    }

    const bool masked = value == DebugView3D::Wireframe || value == DebugView3D::Overdraw || value == DebugView3D::Lods;
    const std::array<std::string_view, 2> needed{"gbuffer", masked ? "outline" : value == DebugView3D::Velocity ? "motion" : "gbuffer"};
    if (const std::optional<std::string_view> missing = shaders.getFeatures().findMissing(needed)) {
        throw std::invalid_argument(Features3D::describeMissing(*missing));
    }

    const gpu::Device::Capabilities& capabilities = device.getGpu().getCapabilities();
    if (!deviceSupport.samplesDepth()) {
        throw std::invalid_argument("This device samples no depth image of the format of 3D views, which the debug views of 3D read.");
    }

    if (value == DebugView3D::Velocity && !capabilities.getFormat(ViewEffect3D::kMotionFormat).render) {
        throw std::invalid_argument("This device draws into no images of half floats, which the debug view \"velocity\" keeps the motion of the surfaces in.");
    }
}

// The camera of a debug view keeps what places the view and drops what changes the light of its surfaces after they drew, so a value reaches the screen as it is.
void Renderer3D::State::takeDebugCamera(Camera3D& target, const Camera3D& given) {
    target = given;
    target.effects.clear();
    target.post = {};
    target.post.toneMapping = "none";
    target.autoExposure.reset();
    target.antialiasing.clear();
    target.samples = 1;
    target.transparency = Camera3D::Transparency::Sorted;
    target.depthPrepass = false;
    const bool clearsColor = given.clear != Camera3D::Clear::None && given.clear != Camera3D::Clear::Depth;
    target.clear = clearsColor ? Camera3D::Clear::Color : given.clear;
    target.background = {};
}

void Renderer3D::State::prepareDebugView(View& view) {
    if (view.debugView != DebugView3D::None && !debugViewShader) {
        debugViewShader = shaders.get("inspect3d");
    }

    const bool masked = view.debugView == DebugView3D::Wireframe || view.debugView == DebugView3D::Overdraw || view.debugView == DebugView3D::Lods;
    if (masked) {
        view.debugMask.prepare(device, view.width, view.height, 1, 1, deviceSupport.getDepthFormat());
    } else {
        view.debugMask.release();
    }

    if (!Substitutes3D::draws(view.debugView) || view.impostor) {
        view.debugValues = {};
        return;
    }

    if (view.debugValues.isValid() && view.debugWidth == view.width && view.debugHeight == view.height && view.debugFormat == view.format) {
        return;
    }

    view.debugValues = device.makeImage({.width = view.width, .height = view.height, .format = view.format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-debug3d-values"});
    view.debugWidth = view.width;
    view.debugHeight = view.height;
    view.debugFormat = view.format;
}

// A debug view covers the image of the view with one triangle that reads the G-buffer, the lists of the lights, and the values or the mask that the surfaces drew.
void Renderer3D::State::drawDebugView(View& view) {
    if (view.debugMask.getImage().isValid()) {
        drawDebugMask(view);
    } else if (view.debugValues.isValid()) {
        drawDebugValues(view, view.debugValues.get());
    }

    const Camera3D& camera = view.camera;
    const float farthest = std::isfinite(camera.farPlane) ? camera.farPlane : std::max(kDebugFarthest, camera.nearPlane * 2.0F);
    const bool orthographic = camera.projection == Camera3D::Projection::Orthographic;
    const bool clearsColor = camera.clear == Camera3D::Clear::Color;
    const float top = view.debugView == DebugView3D::Overdraw ? kDebugLayers : view.debugView == DebugView3D::Velocity ? kDebugMotion : kDebugLights;
    const ShadowPlanner3D::Plan& plan = views[view.leader].shadows;
    const ViewEffect3D::Reconstruction reconstruction = makeReconstruction(view);
    const DebugViewBlock block{
        .settings = {static_cast<float>(view.debugView), depth.reversedDepth ? 0.0F : 1.0F, clearsColor ? 1.0F : 0.0F, top},
        .range = {camera.nearPlane, farthest, orthographic ? 1.0F : 0.0F, static_cast<float>(plan.cascadeCount)},
        .splits = plan.block.splits,
        .size = reconstruction.size,
        .offsets = reconstruction.offsets,
        .depth = reconstruction.depth,
    };

    gpu::Device::Bindings bindings;
    const gpu::Device::Sampler nearest = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    bindings.textures[0] = view.surfaceDepths[view.depthIndex].get();
    bindings.textures[1] = view.surfaceNormals.get();
    if (view.debugMask.getImage().isValid()) {
        bindings.textures[2] = view.debugMask.getImage();
    } else if (view.debugValues.isValid()) {
        bindings.textures[2] = view.debugValues.get();
    } else {
        bindings.textures[2] = view.motion.isValid() ? view.motion.get() : device.getWhiteTexture().getResource()->getImage();
    }

    bindings.samplers[0] = nearest;
    bindLights(bindings, view, view.lightsBuffer);
    if (deviceSupport.getTier() == Tier3D::Modern) {
        bindings.storageBuffers[kClusterWordsStorage] = view.clusterBuffer.getGpuBuffer();
    } else {
        bindings.textures[kLightDataSlot] = view.lightImage.get();
        bindings.samplers[kLightSamplerSlot] = nearest;
    }

    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(device, *debugViewShader, 0, "inspect3d", view.format, gpu::Device::ColorMask::All);
    const gpu::Device::ColorAttachment color{.image = view.target.getColorAttachment(0), .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(device, composer, color, view.width, view.height, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-debug3d-pass");
    ++stats.passes;
    ++stats.drawCalls;
}

// The surfaces of the G-buffer draw their values only where the depth that they wrote is the one that stayed, so what their alpha cuts away and what other surfaces hide keeps the value of the surface in sight. The base color shows the blended surfaces and the overlays over them too, as the view does.
void Renderer3D::State::drawDebugValues(const View& view, gpu::Device::Image values) {
    gpu::Device& gpu = device.getGpu();
    const gpu::Device::ColorAttachment color{.image = values, .load = gpu::Device::Load::Clear, .clear = math::Color::transparent()};
    const gpu::Device::DepthStencilAttachment depthAttachment{.image = view.surfaceDepths[view.depthIndex].get(), .depthLoad = gpu::Device::Load::Keep, .depthStore = gpu::Device::Store::Store};
    composer.beginPass({.colors = std::span(&color, 1), .depthStencil = depthAttachment, .label = "haylen-debug3d-values-pass"});
    ++stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    const bool colors = view.debugView == DebugView3D::BaseColor;
    const RenderWorld3D::Instances instances = view.world->getInstances();
    Applied applied;
    for (const Draw& draw : view.capDraws) {
        const Material3D* const substitute = draw.part == Part::CapFace ? findSubstitute(view, draw, getDrawMesh(instances, draw), getDrawMaterial(view, instances, draw)) : nullptr;
        if (substitute != nullptr) {
            drawSurface(view, draw, *substitute, {.writesDepth = false, .depthTest = DepthTest::Exact}, applied);
        }
    }

    for (const Draw& draw : view.draws) {
        const bool covers = getDrawQueue(draw) <= Queue::Mask;
        if (!covers && (!colors || view.impostor)) {
            break;
        }

        if (draw.part != Part::Surface || isCloud(instances, draw)) {
            continue;
        }

        const Material3D& material = getDrawMaterial(view, instances, draw);
        const Material3D* const substitute = findSubstitute(view, draw, instances.meshes[draw.place], material);
        if (substitute == nullptr) {
            continue;
        }

        // The depth of a surface that fades between two levels of detail or that clip planes cross already leaves its points out, which only the base color reads the mask of.
        Draw shown = draw;
        shown.fade = colors ? draw.fade : std::int8_t{0};
        shown.clips = colors ? draw.clips : 0U;
        MeshState meshState = getMeshState(view, shown, *substitute, false);
        meshState.writesDepth = false;
        if (covers) {
            meshState.depthTest = DepthTest::Exact;
        }

        drawSurface(view, shown, *substitute, meshState, applied);
    }

    composer.endPass();
}

// The layers of the surfaces draw through the projection of the G-buffer, whose depth tells the edges in sight from the hidden ones, and every pass of a material counts as a layer of its own.
void Renderer3D::State::drawDebugMask(View& view) {
    gpu::Device& gpu = device.getGpu();
    const gpu::Device::ColorAttachment color = view.debugMask.getColorAttachment();
    composer.beginPass({.colors = std::span(&color, 1), .depthStencil = view.debugMask.getDepthAttachment(depth.reversedDepth ? 0.0F : 1.0F), .label = "haylen-debug3d-mask"});
    ++stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    const bool sums = view.debugView == DebugView3D::Overdraw;
    const bool levels = view.debugView == DebugView3D::Lods;
    const MaskLayers layers = sums ? MaskLayers::Sum : levels ? MaskLayers::Nearest : MaskLayers::Edges;
    const MaskView mask = makeMaskView(view, true);
    const RenderWorld3D::Instances instances = view.world->getInstances();
    Applied applied;
    for (const Draw& draw : view.draws) {
        const bool counted = coversMask(view, instances, draw) || (sums && draw.pass != 0 && draw.part == Part::Surface);
        if (!counted || isCloud(instances, draw)) {
            continue;
        }

        // The style of the mask holds bytes, one step for each layer and for each level past the first.
        const float value = (levels ? static_cast<float>(draw.level) + 1.0F : 1.0F) / 255.0F;
        drawMaskSurface(view, mask, draw, {.value = value, .layers = layers}, 1, applied);
    }

    composer.endPass();
}

// A surface shader of the app gives its base color through its variant without light, where it has one, and no other value.
const Material3D* Renderer3D::State::findSubstitute(const View& view, const Draw& draw, const Mesh3D& mesh, const Material3D& material) {
    const Material3D* const substitute = substitutes.find(material, mesh, view.debugView, shaders.get("values3d"), frame);
    if (!material.hasShader()) {
        return substitute;
    }

    const graphics::Shader& shader = getSurfaceShader(material);
    if (substitute != nullptr && hasVariant(shader, getColorBits(view, draw, mesh, *substitute) & kMeshVariantBits, Pass::View)) {
        return substitute;
    }

    noteDebugShader(view, shader, {});
    return nullptr;
}

bool Renderer3D::State::hasVariant(const graphics::Shader& shader, std::uint64_t bits, Pass pass) {
    if (meshShader && shader == *meshShader) {
        return true;
    }

    const std::shared_ptr<graphics::ShaderResource>& resource = shader.getResource();
    const std::uint32_t version = shader.getVersion();
    // clang-format off
    const auto found = std::ranges::find_if(knownVariants, [&](const KnownVariant& entry) {
        return entry.bits == bits && entry.pass == pass && entry.version == version && entry.resource.lock() == resource;
    });
    // clang-format on
    if (found != knownVariants.end()) {
        return found->draws;
    }

    std::vector<std::string_view> asked;
    const bool draws = findNearestVariant(shader, bits, pass, asked).has_value();
    std::erase_if(knownVariants, [](const KnownVariant& entry) { return entry.resource.expired(); });
    knownVariants.push_back({.resource = resource, .version = version, .bits = bits, .pass = pass, .draws = draws});
    return draws;
}

// The surfaces of a shader of the app reach a debug view through a variant of the feature, and through one without light for the base color, while the other values come from the standard material alone. The bake of an impostor asked for the variants that it needs before it started.
void Renderer3D::State::noteDebugShader(const View& view, const graphics::Shader& shader, std::string_view feature) {
    if (view.impostor) {
        return;
    }

    const DebugView3D debug = view.debugView;
    const std::string& name = shader.getName();
    if (std::ranges::any_of(notedShaders, [&](const auto& noted) { return noted.first == debug && noted.second == name; })) {
        return;
    }

    notedShaders.emplace_back(debug, name);
    const std::string_view shown = core::EnumNames<DebugView3D>::name(debug);
    if (!feature.empty()) {
        core::Log::info("The debug view \"{}\" leaves out the surfaces of the shader \"{}\", which declares no variant with the feature \"{}\". Add one to its \"@variants\" lines to see them there.", shown, name, feature);
    } else if (debug == DebugView3D::BaseColor) {
        core::Log::info("The debug view \"{}\" shows stripes on the surfaces of the shader \"{}\", which declares no variant without the feature \"lit\". Add one to its \"@variants\" lines to see their color there.", shown, name);
    } else {
        core::Log::info("The debug view \"{}\" shows stripes on the surfaces of the shader \"{}\", since only the standard material gives it that value. Write the value to the base color of the shader and pick the debug view \"baseColor\" to see it.", shown, name);
    }
}

// The masks draw after the G-buffer, whose depth tells the surfaces of a mask in sight from those that other surfaces hide.
void Renderer3D::State::drawPostMasks(View& view) {
    gpu::Device& gpu = device.getGpu();
    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    for (std::size_t index = 0; index < view.postMaskCount; ++index) {
        const PostMaskPass& pass = view.postMasks[index];
        const gpu::Device::ColorAttachment color = pass.mask.getColorAttachment();
        composer.beginPass({.colors = std::span(&color, 1), .depthStencil = pass.mask.getDepthAttachment(depth.reversedDepth ? 0.0F : 1.0F), .label = "haylen-post3d-mask", .views = getViews(view)});
        ++stats.passes;
        gpu.applyViewport(pixels);
        gpu.applyScissor(pixels);

        const MaskView mask = makeMaskView(view, pass.jittered);
        const RenderWorld3D::Instances instances = view.world->getInstances();
        Applied applied;
        for (const Draw& draw : pass.draws) {
            if (!isCloud(instances, draw)) {
                drawMaskSurface(view, mask, draw, {}, pass.mask.getSamples(), applied);
            }
        }

        drawMaskClouds(view, pass);
        composer.endPass();
    }
}

// The clouds of a mask cover it by their alpha over its surfaces, seen where no surface of the G-buffer hides their splats, through the projection of the mask.
void Renderer3D::State::drawMaskClouds(const View& view, const PostMaskPass& pass) {
    if (view.splatDraws == 0) {
        return;
    }

    SplatDrawer3D::Look look = getSplatLook(view);
    if (!pass.jittered) {
        look.eyes[0].viewProjection = view.steadyProjection * view.viewMatrix;
        if (view.eyeLayer == 0) {
            const View& second = views[*view.partner];
            look.eyes[1].viewProjection = second.steadyProjection * second.viewMatrix;
        }
    }

    const RenderWorld3D::Instances instances = view.world->getInstances();
    const SplatDrawer3D::Target target{.format = SurfaceMask3D::kFormat, .depthFormat = getMaskDepthFormat(view), .samples = pass.mask.getSamples(), .sceneDepth = view.surfaceDepths[view.depthIndex].get(), .tolerance = Outline3D::kDepthTolerance};
    for (const Draw& draw : pass.draws) {
        if (isCloud(instances, draw)) {
            drawCloud(view, draw, look, SplatDrawer3D::Part::Seen, target);
        }
    }
}

// The mix writes into the image of the stage, of the light or of the added light, that neither the light before the effect nor its result holds, for both eyes at once in a pass of two views.
gpu::Device::Image Renderer3D::State::mixPostMask(const View& view, std::size_t index, const std::array<graphics::GpuObject<gpu::Device::Image>, 3>& images, gpu::Device::Image before, gpu::Device::Image after) {
    if (!maskShader) {
        maskShader = shaders.get("mask3d");
        maskShader->prepare(device);
    }

    const StepImages::Shape& shape = getStageImages(view, view.postEffects[index]->getStage()).shape;
    const auto spare = std::ranges::find_if(images, [&](const graphics::GpuObject<gpu::Device::Image>& image) { return image.get() != before && image.get() != after; });
    const gpu::Device::Image target = spare->get();

    const PostMaskPass& pass = view.postMasks[view.postMaskOfEffect[index]];
    const MaskBlock block{.settings = {view.postEntries[index]->mask->invert ? 1.0F : 0.0F, 0.0F, 0.0F, 0.0F}};
    gpu::Device::Bindings bindings;
    bindings.textures[0] = before;
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    bindings.textures[1] = after;
    bindings.samplers[1] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    bindings.textures[2] = pass.mask.getImage();
    bindings.samplers[2] = device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const int layers = getViews(view);
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(device, *maskShader, 0, "mask3d", {}, shape.format, gpu::Device::ColorMask::All, layers);
    const gpu::Device::ColorAttachment color{.image = target, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(device, composer, color, shape.width, shape.height, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-post3d-mix-pass", layers);
    return target;
}

// The rows of an image of a transition: the numbers of the depth of its record, its nearest and farthest distances, the depth that a pixel without a surface holds, and whether a view filled its depth. A record without a surface spans a meter, which no pixel reads.
Renderer3D::State::TransitionImageRows Renderer3D::State::getTransitionRows(const graphics::RenderTarget& image) {
    const float cleared = depth.reversedDepth ? 0.0F : 1.0F;
    const auto found = std::ranges::find_if(targetDepthRecords, [&](const TargetDepth& record) { return record.target.lock() == image.getResource(); });
    if (found == targetDepthRecords.end()) {
        return {.range = {0.0F, 1.0F, cleared, 0.0F}};
    }

    const bool drew = found->farthest > found->nearest;
    return {
        .size = found->reconstruction.size,
        .offsets = found->reconstruction.offsets,
        .depth = found->reconstruction.depth,
        .range = {drew ? found->nearest : 0.0F, drew ? found->farthest : 1.0F, cleared, 1.0F},
    };
}

// The transition replaces the pixels of the destination with the mix of its images, so the frame under it shows only through the images.
void Renderer3D::State::compositeTransition(const TransitionDraw& draw, const graphics::FramePass& pass) {
    if (!transitionShader) {
        transitionShader = shaders.get("transition3d");
        transitionShader->prepare(device);
    }

    const Transition& transition = draw.transition;
    const graphics::RenderTarget& outgoing = transition.frames.outgoing;
    const graphics::RenderTarget& incoming = transition.frames.incoming;
    gpu::Device& gpu = device.getGpu();
    gpu.applyViewport(draw.area);
    gpu.applyScissor(draw.area.intersection(pass.bounds));
    gpu.applyPipeline(getCoverPipeline(*transitionShader, "transition3d", pass));

    const gpu::Device::Sampler linear = device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const gpu::Device::Sampler nearest = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu::Device::Bindings bindings;
    bindings.textures[0] = outgoing.getTexture().getResource()->getImage();
    bindings.samplers[0] = linear;
    bindings.textures[1] = incoming.getTexture().getResource()->getImage();
    bindings.samplers[1] = linear;
    bindings.textures[2] = outgoing.getDepthTexture().getResource()->getImage();
    bindings.samplers[2] = nearest;
    bindings.textures[3] = incoming.getDepthTexture().getResource()->getImage();
    bindings.samplers[3] = nearest;
    gpu.applyBindings(bindings);

    const gpu::SurfaceTurn::Matrix turned = gpu::SurfaceTurn::turnClip(kIdentity, gpu.getPassTurns());
    const TurnBlock turn{.turn = {turned[0], turned[1], turned[4], turned[5]}};
    const math::Color color = transition.color;
    const TransitionBlock block{
        .settings = {static_cast<float>(transition.kind), std::clamp(transition.progress, 0.0F, 1.0F), kTransitionEdge, 0.0F},
        .color = {color.r, color.g, color.b, color.a},
        .outgoing = getTransitionRows(outgoing),
        .incoming = getTransitionRows(incoming),
    };
    gpu.applyUniforms(kOutputBlock, std::as_bytes(std::span(&block, 1)));
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.draw(0, 3, 1);
    ++stats.drawCalls;
}

// The tangents of the left and the top edge and the whole width and height between the edges, downward as the pixels of an image run.
std::array<float, 4> Renderer3D::State::makeTangents(const Camera3D::Edges& edges) noexcept {
    const float left = std::tan(edges.left);
    const float top = std::tan(edges.top);
    return {left, -top, std::tan(edges.right) - left, top - std::tan(edges.bottom)};
}

// The first eye takes the left half of the view, and each eye joins the frame as a view of an image of its own and an entry that bends the image against its lens.
void Renderer3D::State::drawLenses(Renderer3D& renderer, const std::shared_ptr<RenderWorld3D>& world, const Camera3D& camera, const Placement& placed, const math::Rect2D& destination, const ViewOptions& options) {
    const math::Rect2D& area = placed.area;
    const math::Rect2D shown = camera.scissor ? placePart(*camera.scissor, destination).intersection(area) : area;
    const math::Rect2D first{area.x, area.y, std::round(area.width * 0.5F), area.height};
    const math::Rect2D second{first.getRight(), area.y, std::max(1.0F, area.width - first.width), area.height};
    const bool swapped = camera.stereo->swapEyes;
    drawLens(renderer, world, camera, swapped ? Camera3D::Eye::Right : Camera3D::Eye::Left, placed, {.area = first, .scissor = shown}, options);
    drawLens(renderer, world, camera, swapped ? Camera3D::Eye::Left : Camera3D::Eye::Right, placed, {.area = second, .scissor = shown}, options);
}

// The image of an eye holds a pixel for each pixel of the display at the center of the lens, where the eye looks most and the lens magnifies least.
void Renderer3D::State::drawLens(Renderer3D& renderer, const std::shared_ptr<RenderWorld3D>& world, const Camera3D& camera, Camera3D::Eye eye, const Placement& placed, LensDraw draw, const ViewOptions& options) {
    const Camera3D::Lenses& viewer = camera.stereo->lenses;
    const float aspect = placed.size.x / placed.size.y;
    draw.block.display = makeTangents(viewer.getDisplayEdges(eye, aspect));
    draw.block.image = makeTangents(viewer.getEyeEdges(eye, aspect));
    draw.block.lens = {viewer.distortion.x, viewer.distortion.y, viewer.aberration.x, viewer.aberration.y};

    const float pixels = placed.size.x * viewer.displayDistance / viewer.displayWidth;
    const auto largest = static_cast<float>(device.getGpu().getCapabilities().maxImageSize);
    const math::Vec2 size{std::clamp(std::round(draw.block.image[2] * pixels), 1.0F, largest), std::clamp(std::round(draw.block.image[3] * pixels), 1.0F, largest)};
    const std::size_t index = lenses.size();
    if (index == lensImages.size()) {
        lensImages.emplace_back();
    }

    graphics::RenderTarget& image = lensImages[index];
    const int width = static_cast<int>(size.x);
    const int height = static_cast<int>(size.y);
    if (!image.isValid() || image.getWidth() != width || image.getHeight() != height) {
        image = device.createRenderTarget(width, height, {.filter = graphics::Texture::Filter::Linear}, {.announcesLoss = false});
    }

    Camera3D through = camera;
    through.viewport = {0.0F, 0.0F, 1.0F, 1.0F};
    through.scissor.reset();
    const math::Rect2D whole{0.0F, 0.0F, size.x, size.y};
    const Sight sight{.camera = &through, .position = camera.getEyePosition(eye), .width = width, .height = height, .viewMatrix = camera.getEyeViewMatrix(eye), .projection = camera.getEyeProjectionMatrix(eye, placed.size, depth.depthRange, depth.reversedDepth), .area = whole, .eye = eye, .feedsWorld = options.feedsWorld, .without = getWithout(options)};
    captureInto(image, math::Color::black(), [&] { composer.addEntry(renderer, addView(world, sight, whole, placed.samples, placed.format), std::nullopt); });

    draw.image = image;
    lenses.push_back(std::move(draw));
    composer.addEntry(renderer, kLensEntry + index, options.order);
}

void Renderer3D::State::compositeLens(const LensDraw& draw, const graphics::FramePass& pass) {
    const math::Rect2D clip = draw.area.intersection(draw.scissor).intersection(pass.bounds);
    if (clip.isEmpty()) {
        return;
    }

    if (!lensShader) {
        lensShader = shaders.get("lens3d");
        lensShader->prepare(device);
    }

    gpu::Device& gpu = device.getGpu();
    gpu.applyViewport(draw.area);
    gpu.applyScissor(clip);
    gpu.applyPipeline(getCoverPipeline(*lensShader, "lens3d", pass));

    gpu::Device::Bindings bindings;
    bindings.textures[0] = draw.image.getTexture().getResource()->getImage();
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    gpu.applyBindings(bindings);

    const gpu::SurfaceTurn::Matrix turned = gpu::SurfaceTurn::turnClip(kIdentity, gpu.getPassTurns());
    const TurnBlock turn{.turn = {turned[0], turned[1], turned[4], turned[5]}};
    gpu.applyUniforms(kOutputBlock, std::as_bytes(std::span(&draw.block, 1)));
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.draw(0, 3, 1);
    ++stats.drawCalls;
}

// The pipelines live with their program, one for each kind of destination, format and count of samples, and write every channel of an image and the colors of a swapchain that shows no transparency.
gpu::Device::Pipeline Renderer3D::State::getCoverPipeline(graphics::Shader& shader, std::string_view name, const graphics::FramePass& pass) {
    const bool swapchain = pass.kind == graphics::FramePass::Kind::Swapchain;
    const std::uint64_t key = (swapchain ? 1U : 0U) | (pass.transparent ? 2U : 0U) | (static_cast<std::uint64_t>(pass.color) << 8U) | (static_cast<std::uint64_t>(pass.samples) << 16U);
    if (const gpu::Device::Pipeline kept = shader.findPipeline(key); kept.isValid()) {
        return kept;
    }

    const gpu::Device::ColorTarget color{.format = pass.color, .writeMask = swapchain && !pass.transparent ? gpu::Device::ColorMask::Rgb : gpu::Device::ColorMask::All};
    const graphics::Shader::Program& program = shader.getProgram(device, name);
    graphics::GpuObject<gpu::Device::Pipeline> made = device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .sampleCount = pass.samples, .swapchain = swapchain, .label = "haylen-cover3d"});
    return shader.keepPipeline(key, std::move(made));
}

// A view keeps the stencil image of the volumes and planar shadows of its lights while it has such lights, and a device without the image draws those lights without shadows.
void Renderer3D::State::prepareScreenShadows(View& view) {
    degradations.add(Degradation3D::Kind::ScreenShadows, view.screenShadowsRefused, deviceSupport.getReason(Degradation3D::Kind::ScreenShadows));
    degradations.add(Degradation3D::Kind::ScreenShadowsCut, view.screenShadowsCut, "The contact shadows, the shadow volumes and the planar shadows of the lights of a 3D view share three channels of one image, so the lights past them cast none of these.");
    if (view.screenShadowCount == 0) {
        view.screenStencil.release();
        return;
    }

    view.screenStencil.prepare(device, view.width, view.height, *deviceSupport.getScreenStencilFormat(), getViews(view));
}

// The channels of the volumes and planar shadows start at full light, which the contact shadows of the view already wrote where they ran, and each light marks its shadows in the stencil and lowers its channel there. The volumes test against the depth of the G-buffer, which the stencil image takes once. The first eye of a pair that draws both eyes in one pass marks and lowers the shadows of both eyes in passes of two views, each eye with its own matrices and plane.
void Renderer3D::State::drawScreenShadows(View& view) {
    if (view.screenShadowCount == 0) {
        return;
    }

    if (!screenShadowsShader) {
        screenShadowsShader = shaders.get("screenshadows3d");
        screenShadowsShader->prepare(device);
    }

    std::array<ViewEffect3D::Eye, gpu::Device::kMultiviewViews> eyes{};
    const ScreenShadows3D::Target target{
        .width = view.width,
        .height = view.height,
        .depth = view.surfaceDepths[view.depthIndex].get(),
        .farDepth = depth.reversedDepth ? 0.0F : 1.0F,
        .eyes = makeEyes(view, false, eyes),
        .occlusion = view.occlusion.get(),
    };
    const std::span<const ScreenShadow> casting(view.screenShadows.data(), view.screenShadowCount);
    const bool contacts = (static_cast<std::uint8_t>(view.outputs.occlusion) & static_cast<std::uint8_t>(gpu::Device::ColorMask::Green)) != 0;
    if (!contacts) {
        std::uint8_t channels = 0;
        for (const ScreenShadow& shadow : casting) {
            channels |= static_cast<std::uint8_t>(1U << static_cast<unsigned>(shadow.channel));
        }

        view.screenStencil.fill(device, composer, *screenShadowsShader, target, static_cast<gpu::Device::ColorMask>(channels));
        ++stats.passes;
        ++stats.drawCalls;
    }

    const std::span<const lighting3d::Light3D> lights = getLights(view);
    const bool volumes = std::ranges::any_of(casting, [&](const ScreenShadow& shadow) { return lights[shadow.place].shadowMethod == lighting3d::Light3D::ShadowMethod::Volume; });
    if (volumes) {
        view.screenStencil.copyDepth(device, composer, *screenShadowsShader, target);
        ++stats.passes;
        ++stats.drawCalls;
    }

    gpu::Device& gpu = device.getGpu();
    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    for (const ScreenShadow& shadow : casting) {
        const lighting3d::Light3D& light = lights[shadow.place];
        composer.beginPass({.depthStencil = view.screenStencil.getMarkAttachment(), .label = "haylen-screenshadows3d-mark-pass", .views = getViews(view)});
        ++stats.passes;
        gpu.applyViewport(pixels);
        gpu.applyScissor(pixels);
        std::array<std::array<float, 4>, gpu::Device::kMultiviewViews> planes{};
        std::size_t planeCount = 0;
        if (light.shadowMethod == lighting3d::Light3D::ShadowMethod::Volume) {
            drawShadowVolumes(view, light);
        } else {
            drawPlanarCasters(view, light);
            for (const ViewEffect3D::Eye& eye : target.eyes) {
                const math::Vec3 normal = turnIntoView(eye.viewMatrix, light.shadowPlane.normal, 0.0F);
                const math::Vec3 point = turnIntoView(eye.viewMatrix, light.shadowPlane.normal * light.shadowPlane.distance, 1.0F);
                planes[planeCount] = {normal.x, normal.y, normal.z, -math::Vec3::dot(normal, point)};
                ++planeCount;
            }
        }

        composer.endPass();
        const auto channel = static_cast<gpu::Device::ColorMask>(1U << static_cast<unsigned>(shadow.channel));
        view.screenStencil.apply(device, composer, *screenShadowsShader, target, channel, std::span(planes.data(), planeCount));
        ++stats.passes;
        ++stats.drawCalls;
    }
}

// Whether a surface of the instance casts its depth into the maps of the lights, unlike the blended ones, which let light through, and those that never cast.
bool Renderer3D::State::castsDepth(const RenderWorld3D::Instances& instances, std::size_t place) const {
    // clang-format off
    return std::ranges::any_of(instances.meshes[place].getSubmeshes(0), [&](const MeshData3D::Submesh& submesh) {
        return planner.getCast(getMaterial(instances.materials[place], submesh.material)) == ShadowPlanner3D::Cast::Depth;
    });
    // clang-format on
}

// Every instance that casts shadows with a mesh that keeps a shadow volume draws its volume while a surface of it holds back the whole light, as an opaque or a masked one does, each copy of a batch with its own matrix, away from a directional light by its shadow distance and from a spot or point light by its range, which a spot or point light skips for an instance that lies past it. The first eye of a pair that draws both eyes in one pass draws each volume for both eyes through the matrix and the row of each eye.
void Renderer3D::State::drawShadowVolumes(const View& view, const lighting3d::Light3D& light) {
    gpu::Device& gpu = device.getGpu();
    const bool positional = light.type != lighting3d::Light3D::Type::Directional;
    const math::Vec3 source = positional ? light.position : light.direction;
    ScreenShadows3D::VolumeBlock block{
        .viewProjection = view.block.viewProjection,
        .light = {source.x, source.y, source.z, positional ? 1.0F : 0.0F},
        .depthRow = view.block.depthRow,
        .clipDepth = view.block.clipDepth,
        .settings = {positional ? light.range : view.shadows.quality.resolve(light).distance, depth.reversedDepth ? 1.0F : 0.0F, view.camera.farPlane, 0.0F},
    };
    ScreenShadows3D::StereoVolumeBlock eyes{.light = block.light, .depthRow = view.stereoBlock.depthRow, .clipDepth = block.clipDepth, .settings = block.settings};
    eyes.viewProjection = view.stereoBlock.viewProjection;
    const bool stereo = view.eyeLayer == 0;
    gpu::Device::Pipeline applied{};
    const RenderWorld3D::Instances instances = view.world->getInstances();
    for (std::size_t place = 0; place < instances.meshes.size(); ++place) {
        const std::optional<Mesh3D::ShadowVolume>& volume = instances.meshes[place].getShadowVolume();
        if (!volume || !ShadowPlanner3D::isCasting(instances, place) || !castsDepth(instances, place)) {
            continue;
        }

        const math::Sphere3D& bounds = instances.bounds[place];
        if (positional && math::Vec3::distance(bounds.center, light.position) > light.range + bounds.radius) {
            continue;
        }

        gpu::Device::Bindings bindings;
        bindings.vertexBuffers[0] = volume->vertices.getGpuBuffer();
        bindings.indexBuffer = volume->indices.getGpuBuffer();
        bool bound = false;
        const RenderWorld3D::Batch& batch = instances.batches[place];
        const std::size_t copies = batch.batched ? batch.copies.transforms.size() : 1;
        for (std::size_t copy = 0; copy < copies; ++copy) {
            if (batch.batched && !batch.copies.isVisible(copy)) {
                continue;
            }

            const math::Mat4 model = batch.batched ? instances.transforms[place] * batch.copies.transforms[copy] : instances.transforms[place];

            // A mirrored volume turns its faces the other way around, and the pipeline of the other side takes the blocks and the bindings again.
            const gpu::Device::Pipeline pipeline = view.screenStencil.getVolumePipeline(device, *screenShadowsShader, view.logarithmicDepth, depth.reversedDepth, model.getLinear().getDeterminant() < 0.0F);
            if (pipeline != applied) {
                gpu.applyPipeline(pipeline);
                applied = pipeline;
                bound = false;
                if (view.logarithmicDepth) {
                    gpu.applyUniforms(ScreenShadows3D::kVolumeDepthBlock, std::as_bytes(std::span(&view.logDepth, 1)));
                }
            }

            if (!bound) {
                gpu.applyBindings(bindings);
                bound = true;
            }

            block.model = model.values;
            eyes.model = model.values;
            if (stereo) {
                gpu.applyUniforms(ScreenShadows3D::kVolumeBlock, std::as_bytes(std::span(&eyes, 1)));
            } else {
                gpu.applyUniforms(ScreenShadows3D::kVolumeBlock, std::as_bytes(std::span(&block, 1)));
            }

            gpu.draw(0, static_cast<int>(volume->indexCount), 1);
            ++stats.drawCalls;
        }
    }
}

// Whether the camera of the view stands in front of the plane, 1, or behind it, -1. The parallel rays of an orthographic camera come from the side that it looks away from.
float Renderer3D::State::getPlaneSide(const math::Plane3D& plane, const ViewBlock& block) noexcept {
    const std::array<float, 16>& matrix = block.viewProjection;
    const bool parallel = matrix[3] == 0.0F && matrix[7] == 0.0F && matrix[11] == 0.0F;
    const math::Vec3 along{block.depthRow[0], block.depthRow[1], block.depthRow[2]};
    const math::Vec3 eye{block.eye[0], block.eye[1], block.eye[2]};
    const float side = parallel ? -math::Vec3::dot(plane.normal, along) : plane.getSignedDistance(eye);
    return side < 0.0F ? -1.0F : 1.0F;
}

// The casters of a planar shadow draw as they cast into the atlas, with every point flattened onto the shadow plane along the line from the light before the camera sees it, and mark the stencil wherever they land, for both eyes at once through the variants of `stereo` in the first eye of a pair that draws both eyes in one pass.
void Renderer3D::State::drawPlanarCasters(View& view, const lighting3d::Light3D& light) {
    const bool positional = light.type != lighting3d::Light3D::Type::Directional;
    const math::Vec4 source = positional ? math::Vec4::fromVec3(light.position, 1.0F) : math::Vec4::fromVec3(-light.direction, 0.0F);
    const math::Mat4 flattening = ScreenShadows3D::getFlattening(light.shadowPlane, source);
    const math::Vec3 seen = positional ? light.position : light.direction.getNormalized();
    CasterPass pass{.format = *deviceSupport.getScreenStencilFormat(), .samples = 1, .label = "haylen-screenshadows3d-planar", .view = &view, .stream = &getStream(view), .viewBlock = view.block, .instances = view.world->getInstances(), .alphaNoise = std::max(view.alphaNoise, 0.0F), .shadows = true, .planar = true, .ray = std::array{seen.x, seen.y, seen.z, positional ? 1.0F : 0.0F}};
    pass.viewBlock.viewProjection = (math::Mat4{view.block.viewProjection} * flattening).values;
    pass.viewBlock.up[3] = getPlaneSide(light.shadowPlane, view.block);
    if (view.eyeLayer == 0) {
        pass.stereoBlock = view.stereoBlock;
        for (std::array<float, 16>& eye : pass.stereoBlock->viewProjection) {
            eye = (math::Mat4{eye} * flattening).values;
        }
    }
    for (std::uint32_t place = 0; place < pass.instances.meshes.size(); ++place) {
        if (!ShadowPlanner3D::isCasting(pass.instances, place) || !ScreenShadows3D::reachesOver(light.shadowPlane, pass.instances, place)) {
            continue;
        }

        const Mesh3D& mesh = pass.instances.meshes[place];
        const std::span<const MeshData3D::Submesh> submeshes = mesh.getSubmeshes(0);
        for (std::uint32_t submesh = 0; submesh < submeshes.size(); ++submesh) {
            const Material3D& material = getMaterial(pass.instances.materials[place], submeshes[submesh].material);
            if (planner.getCast(material) == ShadowPlanner3D::Cast::Depth) {
                const ClipPlanes3D::Side side = getCasterSide(pass.instances, place, material);
                for (const bool mirrored : {false, true}) {
                    if (side != ClipPlanes3D::Side::Cut && pass.instances.getCopyCount(place, mirrored) != 0) {
                        drawCaster(pass, {.key = mirrored ? ShadowPlanner3D::kMirroredKey : 0U, .place = place, .submesh = submesh, .clips = side == ClipPlanes3D::Side::Crossed ? ClipOwners3D::ofShadow(pass.instances, place, material).getNumber() : 0U});
                    }
                }
            }
        }
    }
}

// The effects run in the order that the camera names them, on the G-buffer of the view and the images of the frame before, and write the light of its screen, which its lit surfaces then read.
void Renderer3D::State::runEffects(View& view) {
    if (view.effects.empty()) {
        return;
    }

    std::array<ViewEffect3D::Eye, gpu::Device::kMultiviewViews> eyes{};
    std::array<ViewEffect3D::Eye, gpu::Device::kMultiviewViews> previousEyes{};
    const ViewEffect3D::Surfaces surfaces{
        .device = device,
        .composer = composer,
        .shaders = shaders,
        .camera = view.camera,
        .tier = deviceSupport.getTier(),
        .view = static_cast<std::size_t>(&view - views.data()),
        .frame = getEffectFrame(view),
        .stillFrames = view.stillFrames,
        .width = view.width,
        .height = view.height,
        .eyes = makeEyes(view, false, eyes),
        .depth = view.surfaceDepths[view.depthIndex].get(),
        .farDepth = depth.reversedDepth ? 0.0F : 1.0F,
        .normals = view.surfaceNormals.get(),
        .motion = view.motion.get(),
        .history = view.history,
        .previousDepth = view.motion.isValid() ? view.surfaceDepths[view.depthIndex ^ 1U].get() : gpu::Device::Image{},
        .previousEyes = makePreviousEyes(view, previousEyes),
        .previousLight = view.previousLight.get(),
        .occlusion = view.occlusion.get(),
        .reflections = view.outputs.reflections ? view.reflections.get() : gpu::Device::Image{},
        .indirect = view.outputs.indirect ? view.indirect.get() : gpu::Device::Image{},
        .contactLights = std::span(view.contactLights.data(), view.contactCount),
        .pixelsPerPoint = getViewPixelsPerPoint(view),
        .tile = view.tile,
        .parameters = parameters,
    };

    for (std::size_t index = 0; index < view.effects.size(); ++index) {
        composer.pushDebugGroup(view.effectNames[index]);
        view.settling = view.effects[index]->render(surfaces) || view.settling;
        composer.popDebugGroup();
        ++stats.effects;
    }
}

// The light that the view drew goes without its exposure into the image that its effects read in the next frame.
void Renderer3D::State::keepLight(const View& view) {
    if (!view.previousLight.isValid()) {
        return;
    }

    if (!historyShader) {
        historyShader = shaders.get("history3d");
        historyShader->prepare(device);
    }

    // The light that an antialiasing took to the size of the area averages down to the size of the view, and any other light keeps its pixels.
    const graphics::Texture::Filter filter = view.upscales ? graphics::Texture::Filter::Linear : graphics::Texture::Filter::Nearest;
    gpu::Device::Bindings bindings;
    bindings.textures[0] = view.light;
    bindings.samplers[0] = device.getSampler({.filter = filter, .mipmaps = false});
    const LuminanceBlock settings{.settings = {1.0F / view.exposure, view.compresses ? 1.0F : 0.0F, 0.0F, 0.0F}};
    const gpu::Device::ColorAttachment color{.image = view.previousLight.get(), .load = gpu::Device::Load::DontCare};
    const int passViews = getViews(view);
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(device, *historyShader, 0, "history3d", {}, ViewEffect3D::kLightFormat, gpu::Device::ColorMask::All, passViews);
    ScreenPass3D::draw(device, composer, color, view.width, view.height, pipeline, bindings, std::as_bytes(std::span(&settings, 1)), "haylen-history3d-pass", passViews);
    ++stats.passes;
    ++stats.drawCalls;
}

// The tiles take their rates once the program compiled, in a view that holds the light of the frame before at its size, and every other frame shades every pixel.
void Renderer3D::State::measureShadingRates(View& view) {
    if (!view.coarse || !shadingRateProgram->isReady(device) || !view.history) {
        return;
    }

    view.shadingRates.measure(device, composer, shadingRateProgram->getPipeline(device), {.previousLight = view.previousLight.get(), .motion = view.motion.get()});
    view.measuredRates = true;
}

// The opaque lit surfaces of a view shade once for several pixels of its tiles, while a surface that leaves points out, and one that writes its own depth, would leave out or move whole blocks of pixels.
bool Renderer3D::State::shadesCoarsely(const View& view, const MeshState& meshState, std::uint64_t bits) noexcept {
    return view.coarse && meshState.alpha == AlphaDraw::Solid && (bits & kLitBit) != 0 && (bits & (kMaskBit | kLogDepthBit)) == 0;
}

// The numbers of `ViewEffect3D::Reconstruction`: the size of the view and whether its depth is logarithmic, the entries of the projection, stored by columns, that place a point along x and y and give the w of clip space, and the numbers that turn a depth of the depth image into a distance: the entries of the projection that give the depth of clip space with the scale and offset of the range of depth of the graphics API, or the settings of logarithmic depth.
ViewEffect3D::Reconstruction Renderer3D::State::makeReconstruction(const View& view) const noexcept {
    const std::array<float, 16>& projection = view.projection.values;
    const bool negativeOne = depth.depthRange == math::Mat4::DepthRange::NegativeOneToOne;
    ViewEffect3D::Reconstruction reconstruction{
        .size = {static_cast<float>(view.width), static_cast<float>(view.height), 0.0F, view.logarithmicDepth ? 1.0F : 0.0F},
        .projection = {projection[0], projection[5], projection[8], projection[9]},
        .offsets = {projection[12], projection[13], projection[11], projection[15]},
        .depth = {projection[10], projection[14], negativeOne ? 0.5F : 1.0F, negativeOne ? 0.5F : 0.0F},
    };

    if (view.logarithmicDepth) {
        reconstruction.depth = view.logDepth;
    }

    return reconstruction;
}

// A view draws one view in each pass, and the first eye of a pair that draws both eyes in one pass draws two.
int Renderer3D::State::getViews(const View& view) noexcept {
    return view.eyeLayer == 0 ? gpu::Device::kMultiviewViews : 1;
}

// The eyes that the steps of a view see in the order of the layers of its images: the view, and the second eye of a pair that draws both eyes in one pass, with the projection that the frame drew through, which holds the jitter of the frame, or the steady projection without it.
std::span<const ViewEffect3D::Eye> Renderer3D::State::makeEyes(const View& view, bool steady, std::array<ViewEffect3D::Eye, gpu::Device::kMultiviewViews>& eyes) const noexcept {
    const auto count = static_cast<std::size_t>(getViews(view));
    for (std::size_t index = 0; index < count; ++index) {
        const View& eye = index == 0 ? view : views[*view.partner];
        eyes[index] = {.viewMatrix = eye.viewMatrix, .projection = steady ? eye.steadyProjection : eye.projection, .reconstruction = makeReconstruction(eye)};
    }

    return std::span<const ViewEffect3D::Eye>(eyes.data(), count);
}

// The eyes of a view in the frame before, as many as it sees in this frame, which hold this frame where the view has no frame before.
std::span<const ViewEffect3D::Eye> Renderer3D::State::makePreviousEyes(const View& view, std::array<ViewEffect3D::Eye, gpu::Device::kMultiviewViews>& eyes) const noexcept {
    const auto count = static_cast<std::size_t>(getViews(view));
    for (std::size_t index = 0; index < count; ++index) {
        const View& eye = index == 0 ? view : views[*view.partner];
        eyes[index] = {.viewMatrix = eye.previousViewMatrix, .projection = eye.previousProjection, .reconstruction = eye.previousReconstruction};
    }

    return std::span<const ViewEffect3D::Eye>(eyes.data(), count);
}

// The clear color of a view in linear light, premultiplied, which a view of 8 bits keeps compressed as its surfaces keep their light.
math::Color Renderer3D::State::getClearLight(const View& view) noexcept {
    math::Color light = view.camera.clearColor.getLinear();
    if (view.compresses) {
        light = {light.r / (1.0F + light.r), light.g / (1.0F + light.g), light.b / (1.0F + light.b), light.a};
    }

    return light.getPremultiplied();
}

// Draws the sorted draws of a view into its image, applying a pipeline, the bindings and the material block only when they change. The depth prepass draws the depth of the opaque surfaces first, and the sky queue draws between the masked surfaces and the blended ones.
void Renderer3D::State::drawView(View& view) {
    gpu::Device& gpu = device.getGpu();
    const bool weighing = view.weightedDraws > 0;
    gpu::Device::ColorAttachment color = getViewColor(view, true, !view.split, view.transmits);
    const gpu::Device::DepthStencilAttachment depthAttachment = getViewDepth(view, true, !view.split);
    composer.beginPass({.colors = std::span(&color, 1), .depthStencil = depthAttachment, .label = "haylen-view3d-pass", .views = getViews(view), .shadingRates = view.measuredRates ? view.shadingRates.getImage() : gpu::Device::Image{}});
    ++stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    const bool backgroundDepth = view.camera.background.depth.isValid();
    if (backgroundDepth) {
        drawBackgroundDepth(view);
    }

    const bool prepassed = view.prepassed;
    if (prepassed) {
        drawDepthSurfaces(view, Queue::Opaque, getViewBits(view), true);
    }

    // The weighted surfaces draw in passes of their own after the pass of the view, and the overlays after them in the pass that lays them over the view.
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const std::size_t overlays = weighing ? findOverlays(view) : view.draws.size();
    const std::size_t lastPass = weighing ? view.draws.size() : findLastPass(view, 0, overlays, DrawPass::View);
    Applied applied;
    bool skyDrawn = !showsBackground(view) && !fogsBackground(view);
    if (view.traced != nullptr) {
        if (!skyDrawn) {
            drawSky(view);
            skyDrawn = true;
        }

        drawPaths(view, applied);
    }

    drawCaps(view, applied);
    DrawPass current = DrawPass::View;
    bool addedCleared = false;
    for (std::size_t index = 0; index < overlays; ++index) {
        const Draw& draw = view.draws[index];
        const Material3D& material = getDrawMaterial(view, instances, draw);
        const Material3D::Options& options = material.getOptions();
        const Queue queue = getQueue(material);
        const Queue drawQueue = getDrawQueue(draw);
        if (isUntoned(material) || showsPaths(view, draw, material)) {
            continue;
        }

        if (!skyDrawn && drawQueue >= Queue::Blend) {
            drawSky(view);
            skyDrawn = true;
            applied = {};
        }

        if (weighing && isWeighted(view, instances, draw, material)) {
            continue;
        }

        // The blended surfaces draw in a pass of their own where the transmissive ones read the light behind them, which the pass of the view ends to copy, where the view keeps the light that they add in the second color of its image, and where a cloud of splats draws, whose layer covers the view in a pass that starts there.
        const DrawPass pass = getDrawPass(view, material, drawQueue);
        const bool cloud = isCloud(instances, draw);
        const std::size_t cloudsEnd = cloud ? findCloudsEnd(view, instances, index) : index;
        if (pass != current || cloud) {
            composer.endPass();
            if (view.transmits && current == DrawPass::View) {
                copyLight(view);
            }

            if (cloud) {
                drawSplats(view, index, cloudsEnd);
            }

            beginBlendedPass(view, pass, !addedCleared, index == lastPass, view.transmits && current == DrawPass::View ? "haylen-transmission3d-pass" : "haylen-blended3d-pass");
            addedCleared = addedCleared || pass == DrawPass::Added;
            current = pass;
            applied = {};
        }

        // The splats of a run of clouds blended in the layer of the view, which covers the light behind them as one surface.
        if (cloud) {
            laySplats(view, instances.splats[draw.place]->getColorSpace(), pass == DrawPass::Added);
            index = cloudsEnd - 1;
            continue;
        }

        MeshState meshState = getMeshState(view, draw, material, pass == DrawPass::Added);

        // A blended surface that draws its depth first draws its color only where that depth is its own, on its nearest layer, and a double-sided blended surface draws its back faces before its front faces unless it takes a single pass.
        if (queue == Queue::Blend && options.depthWrite == Material3D::DepthWrite::Prepass && drawQueue != Queue::Overlay) {
            drawDepthSurface(view, draw, getViewBits(view), true, meshState.adds, applied);
            meshState.depthTest = DepthTest::Equal;
            meshState.writesDepth = false;
        } else if (queue == Queue::Blend && options.doubleSided && !options.singlePass) {
            meshState.faces = Faces::Back;
            drawSurface(view, draw, meshState, applied);
            meshState.faces = Faces::Front;
        }

        drawSurface(view, draw, meshState, applied);
    }

    if (!skyDrawn) {
        drawSky(view);
    }

    composer.endPass();
    if (weighing) {
        layOverlays(view, overlays, !addedCleared);
    } else {
        // The paths may show every surface that would draw in the passes after the one of the view, the last of which ends its image.
        if (view.traced != nullptr && view.split && current == DrawPass::View) {
            current = view.blendsAdded ? DrawPass::Added : DrawPass::Light;
            beginBlendedPass(view, current, !addedCleared, true, "haylen-blended3d-pass");
            composer.endPass();
        }

        resolveAdded(view, current);
    }

    if (view.weighted) {
        resolveView(view, 0);
        if (view.blendsAdded) {
            resolveView(view, 1);
        }
    }
}

// The surfaces without tone mapping draw after every other surface of the view, in the order of their queues, into the last color of its image, which their pass clears, over the depth of the view, which they test and write as their materials say, through the projection without the jitter of the antialiasing, so their edges hold still while the antialiasing gathers frames. The samples of that color resolve as the pass ends, or by their weights in a pass of their own on a device that reads them one by one.
void Renderer3D::State::drawUntoned(View& view) {
    if (view.untonedDraws == 0) {
        view.untoned = {};
        return;
    }

    view.steadyBlock = view.block;
    view.steadyBlock.viewProjection = (view.steadyProjection * view.viewMatrix).values;
    const std::size_t index = view.target.getColorCount() - 1;
    const gpu::Device::Image resolved = view.target.getTexture(index).getResource()->getImage();
    gpu::Device::ColorAttachment color{.image = view.target.getColorAttachment(index), .load = gpu::Device::Load::Clear, .clear = math::Color::transparent()};
    if (view.samples > 1 && !view.weighted) {
        color.resolve = resolved;
    }

    const bool keeps = view.camera.clear == Camera3D::Clear::None;
    const gpu::Device::Store store = keeps ? gpu::Device::Store::Store : gpu::Device::Store::Discard;
    gpu::Device::DepthStencilAttachment depthAttachment{.image = view.weighted ? view.sampleDepth.get() : view.target.getDepthAttachment(), .depthLoad = gpu::Device::Load::Keep, .depthStore = store};
    if (view.stencilDepth) {
        depthAttachment.stencilLoad = gpu::Device::Load::Keep;
        depthAttachment.stencilStore = store;
    }

    composer.beginPass({.colors = std::span(&color, 1), .depthStencil = depthAttachment, .label = "haylen-untoned3d-pass", .views = getViews(view)});
    ++stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    device.getGpu().applyViewport(pixels);
    device.getGpu().applyScissor(pixels);
    const RenderWorld3D::Instances instances = view.world->getInstances();
    Applied applied;
    for (const Draw& draw : view.draws) {
        const Material3D& material = getDrawMaterial(view, instances, draw);
        if (!isUntoned(material)) {
            continue;
        }

        const Material3D::Options& options = material.getOptions();
        MeshState meshState{.faces = options.doubleSided ? Faces::Both : Faces::Front, .writesDepth = writesDepth(options), .alpha = getAlphaDraw(options, view.samples, draw.clips != 0), .render = RenderState::of(options), .steady = true};
        if (getDrawQueue(draw) == Queue::Overlay) {
            meshState.depthTest = DepthTest::Always;
            meshState.writesDepth = false;
        } else if (getQueue(material) == Queue::Blend && options.doubleSided && !options.singlePass) {
            meshState.faces = Faces::Back;
            drawSurface(view, draw, meshState, applied);
            meshState.faces = Faces::Front;
        }

        drawSurface(view, draw, meshState, applied);
    }

    composer.endPass();
    if (view.samples > 1 && view.weighted) {
        resolveView(view, index);
    }

    view.untoned = resolved;
}

// How the fog of a view meets a surface, by the numbers of `haylen/3d/draw3d.glsl`: not at all for one that takes none or draws without tone mapping, over the light that the surface hides from what lies behind it, or, for a surface that changes the light behind it, which already holds its fog, only as less of that change.
float Renderer3D::State::getFogKind(const Material3D::Options& options) noexcept {
    if (!options.fog || !options.toneMapped) {
        return 0.0F;
    }

    if (options.alphaMode != Material3D::AlphaMode::Blend) {
        return 1.0F;
    }

    switch (options.blend) {
    case Material3D::Blend::Normal:
    case Material3D::Blend::Premultiplied:
    case Material3D::Blend::Custom:
        break;
    case Material3D::Blend::Additive:
    case Material3D::Blend::Subtractive:
        return 2.0F;
    case Material3D::Blend::Multiply:
        return 3.0F;
    }

    return 1.0F;
}

bool Renderer3D::State::isUntoned(const Material3D& material) noexcept {
    return !material.getOptions().toneMapped;
}

// A pair of eyes draws in one pass of two views in a frame where the device draws two views at once into the layers of its images, the app keeps the variants of `stereoViews`, both eyes draw images of the same size and format of one sample, which is all a pass of two views draws into, and every shader of their surfaces draws two views. Everything the eyes draw then runs on both at once: the background with its depth, the logarithmic depth, the G-buffer and every step that reads it, the effects of the screen, the volumes and planar shadows of the lights, the soft, weighted, transmissive and blended surfaces with the light they add, the outlines, the masks of the effects, the debug drawings, the antialiasing, the effects of the lens and the display. The first eye then lists its lights in the clusters of the group camera, which both eyes read, and otherwise each eye draws in a pass of its own as any view of a group camera does.
void Renderer3D::State::mergeEyes() {
    for (const auto& [first, second] : eyePairs) {
        if (!canMergeEyes(views[first], views[second])) {
            continue;
        }

        View& left = views[first];
        left.eyeLayer = 0;
        views[second].eyeLayer = 1;
        left.outline.addBounds(views[second].outline);
        const auto globals = static_cast<std::size_t>(left.lights.counts[0]);
        const std::size_t taken = left.lightCandidates.size() - left.lightsCut;
        buildClusters(left, globals, taken);
        ++stats.stereoViews;
    }
}

bool Renderer3D::State::canMergeEyes(const View& first, const View& second) {
    const gpu::Device::Capabilities& capabilities = device.getGpu().getCapabilities();
    const bool shown = first.debugView == DebugView3D::None && second.debugView == DebugView3D::None;
    if (!shown || !capabilities.multiview || !capabilities.depthLayers || !shaders.getFeatures().has("stereoViews")) {
        return false;
    }

    const bool alike = first.width == second.width && first.height == second.height && first.format == second.format && first.samples == 1 && second.samples == 1 && first.untonedDraws == 0 && second.untonedDraws == 0;
    if (!alike) {
        return false;
    }

    const RenderWorld3D::Instances instances = first.world->getInstances();
    // clang-format off
    const auto draws = [this, &first, &instances](const Draw& draw) {
        return drawsStereo(getSurfaceShader(getDrawMaterial(first, instances, draw)));
    };
    // clang-format on
    return std::ranges::all_of(first.capDraws, draws) && std::ranges::all_of(first.draws, draws);
}

// A shader draws the surfaces of a pass of two views when its variants take `stereo` and none of them writes the depth of the points that its hook moves, which follows the matrix of one eye. The answer stays with the contents of the shader, so a frame that draws what the frame before drew asks no shader again.
bool Renderer3D::State::drawsStereo(const graphics::Shader& shader) {
    const std::shared_ptr<graphics::ShaderResource>& resource = shader.getResource();
    const std::uint32_t version = shader.getVersion();
    const auto found = std::ranges::find_if(stereoShaders, [&resource](const StereoShader& entry) { return entry.resource.lock() == resource; });
    if (found != stereoShaders.end() && found->version == version) {
        return found->draws;
    }

    const std::vector<std::string_view> features = shader.getFeatures();
    const bool draws = std::ranges::find(features, "stereo") != features.end() && std::ranges::find(features, kFragmentDepth) == features.end();
    if (found != stereoShaders.end()) {
        found->version = version;
        found->draws = draws;
        return draws;
    }

    std::erase_if(stereoShaders, [](const StereoShader& entry) { return entry.resource.expired(); });
    stereoShaders.push_back({.resource = resource, .version = version, .draws = draws});
    return draws;
}

// The first eye of a pair that draws both eyes in one pass draws into a color and a depth of two layers, and into a second color of two layers for the light that its blended surfaces add where it keeps it, which it keeps while its size and format stay, and which go once the eyes draw apart.
void Renderer3D::State::prepareStereoImages(View& view) {
    if (view.eyeLayer != 0) {
        view.stereoColor = {};
        view.stereoDepth = {};
        view.stereoAdded = {};
        return;
    }

    constexpr auto kArray = gpu::Device::TextureType::Array;
    const bool kept = view.stereoColor.isValid() && view.stereoWidth == view.width && view.stereoHeight == view.height && view.stereoFormat == view.format && view.stereoDepthFormat == view.depthFormat;
    if (!kept) {
        view.stereoColor = device.makeImage({.type = kArray, .width = view.width, .height = view.height, .layers = gpu::Device::kMultiviewViews, .format = view.format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-view3d-stereo"});
        view.stereoDepth = device.makeImage({.type = kArray, .width = view.width, .height = view.height, .layers = gpu::Device::kMultiviewViews, .format = view.depthFormat, .kind = gpu::Device::ImageKind::DepthStencil, .label = "haylen-view3d-stereo-depth"});
        view.stereoAdded = {};
        view.stereoWidth = view.width;
        view.stereoHeight = view.height;
        view.stereoFormat = view.format;
        view.stereoDepthFormat = view.depthFormat;
    }

    if (!view.blendsAdded) {
        view.stereoAdded = {};
    } else if (!view.stereoAdded.isValid()) {
        view.stereoAdded = device.makeImage({.type = kArray, .width = view.width, .height = view.height, .layers = gpu::Device::kMultiviewViews, .format = view.format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-added3d-stereo"});
    }
}

// The block of both eyes takes the matrices, rows and axes of each eye from the block of its view, and what the eyes share from the first, with the sight of the group camera that the clusters of the first eye follow.
void Renderer3D::State::writeStereoBlock(View& view, const View& second) {
    StereoViewBlock& block = view.stereoBlock;
    const std::array<const ViewBlock*, 2> eyes{&view.block, &second.block};
    for (std::size_t eye = 0; eye < eyes.size(); ++eye) {
        const ViewBlock& source = *eyes[eye];
        block.viewProjection[eye] = source.viewProjection;
        block.previousViewProjection[eye] = source.previousViewProjection;
        block.depthRow[eye] = source.depthRow;
        block.previousDepthRow[eye] = source.previousDepthRow;
        block.eye[eye] = {source.eye[0], source.eye[1], source.eye[2], 0.0F};
        block.right[eye] = {source.right[0], source.right[1], source.right[2], 0.0F};
        block.up[eye] = source.up;
    }

    block.clipDepth = view.block.clipDepth;
    block.pixels = view.block.pixels;
    block.times = {view.block.time, view.block.previousTime, 0.0F, 0.0F};
    block.groupViewProjection = (view.groupProjection * view.group.getViewMatrix()).values;
}

// The first eye of a pair that draws both eyes in one pass draws its surfaces through the block of both eyes, and every other view through its own.
void Renderer3D::State::applyViewBlock(const View& view) {
    gpu::Device& gpu = device.getGpu();
    if (view.eyeLayer == 0) {
        gpu.applyUniforms(kViewBlock, std::as_bytes(std::span(&view.stereoBlock, 1)));
        return;
    }

    gpu.applyUniforms(kViewBlock, std::as_bytes(std::span(&view.block, 1)));
}

// The bits of the variants that every surface of a view takes: logarithmic depth, and the two eyes of a pass of two views.
std::uint64_t Renderer3D::State::getViewBits(const View& view) noexcept {
    return (view.logarithmicDepth ? kLogDepthBit : 0U) | (view.eyeLayer == 0 ? kStereoBit : 0U);
}

// The weighted surfaces of a view draw into their sums and their revealage, which a pass lays over the light of the view, and the overlays draw over them in that pass, or in passes of the light alone from an overlay cut by a mask on, in a view that keeps the light that its blended surfaces add.
void Renderer3D::State::layOverlays(const View& view, std::size_t overlays, bool clearsAdded) {
    drawWeighted(view);
    const DrawPass laid = view.blendsAdded ? DrawPass::Added : DrawPass::Light;
    const std::size_t lastPass = view.blendsAdded ? findLastPass(view, overlays, view.draws.size(), laid) : overlays;
    beginBlendedPass(view, laid, clearsAdded, lastPass == overlays, "haylen-weighted3d-pass");
    layWeighted(view);

    const RenderWorld3D::Instances instances = view.world->getInstances();
    DrawPass current = laid;
    Applied overlaid;
    for (std::size_t index = overlays; index < view.draws.size(); ++index) {
        const Draw& draw = view.draws[index];
        const Material3D& material = getDrawMaterial(view, instances, draw);
        const Material3D::Options& options = material.getOptions();
        if (isUntoned(material) || showsPaths(view, draw, material)) {
            continue;
        }

        const DrawPass pass = view.blendsAdded ? getDrawPass(view, material, getDrawQueue(draw)) : DrawPass::Light;
        if (pass != current) {
            composer.endPass();
            beginBlendedPass(view, pass, false, index == lastPass, "haylen-blended3d-pass");
            current = pass;
            overlaid = {};
        }

        const MeshState meshState{.faces = options.doubleSided ? Faces::Both : Faces::Front, .writesDepth = false, .depthTest = DepthTest::Always, .alpha = getAlphaDraw(options, view.samples, draw.clips != 0 && pass != DrawPass::Added), .adds = pass == DrawPass::Added, .render = RenderState::of(options)};
        drawSurface(view, draw, meshState, overlaid);
    }

    composer.endPass();
    resolveAdded(view, current);
}

// The place of the first overlay of a view that weighs, whose overlays draw after its weighted surfaces, past every draw of the other queues, which the order of the draws keeps before them.
std::size_t Renderer3D::State::findOverlays(const View& view) {
    const auto found = std::ranges::find_if(view.draws, [](const Draw& draw) { return getDrawQueue(draw) == Queue::Overlay; });
    return static_cast<std::size_t>(found - view.draws.begin());
}

// A draw of the blended queues draws in a pass of the blended surfaces in a view whose transmissive surfaces read the light behind them or that keeps the light that its blended surfaces add, into that light too unless an alpha mask cuts it, which only the programs of the surfaces that transmit in the view do there.
Renderer3D::State::DrawPass Renderer3D::State::getDrawPass(const View& view, const Material3D& material, Queue queue) noexcept {
    if (!(view.transmits || view.blendsAdded || view.splatDraws > 0) || queue < Queue::Blend) {
        return DrawPass::View;
    }

    const Material3D::Options& options = material.getOptions();
    const bool cut = isMasked(options) && !(view.transmits && Material3D::isTransmissive(options));
    return view.blendsAdded && !cut ? DrawPass::Added : DrawPass::Light;
}

// The place of the draw from which the draws of a range draw in their last pass, past the weighted surfaces that a view draws apart, or the end of the range when they never leave the pass they start in, so that pass resolves the samples of the view as it ends.
std::size_t Renderer3D::State::findLastPass(const View& view, std::size_t first, std::size_t end, DrawPass pass) {
    const RenderWorld3D::Instances instances = view.world->getInstances();
    std::size_t last = first;
    for (std::size_t index = first; index < end; ++index) {
        const Draw& draw = view.draws[index];
        const Material3D& material = getDrawMaterial(view, instances, draw);
        if (isUntoned(material) || showsPaths(view, draw, material) || (view.weightedDraws > 0 && isWeighted(view, instances, draw, material))) {
            continue;
        }

        // Each run of clouds of splats starts a pass, which lays its layer over the view.
        const DrawPass drawn = getDrawPass(view, material, getDrawQueue(draw));
        const bool cloud = isCloud(instances, draw);
        if (drawn != pass || cloud) {
            last = index;
            pass = drawn;
        }

        if (cloud) {
            index = findCloudsEnd(view, instances, index) - 1;
        }
    }

    return last;
}

// The samples of the added light of a view resolve as its last pass ends, and in a pass of their own after a last pass that drew the light alone.
void Renderer3D::State::resolveAdded(const View& view, DrawPass lastPass) {
    if (!view.blendsAdded || view.samples == 1 || view.weighted || lastPass == DrawPass::Added) {
        return;
    }

    const gpu::Device::ColorAttachment added{.image = view.target.getColorAttachment(1), .load = gpu::Device::Load::Keep, .resolve = view.target.getTexture(1).getResource()->getImage()};
    composer.beginPass({.colors = std::span(&added, 1), .label = "haylen-added3d-resolve-pass"});
    ++stats.passes;
    composer.endPass();
}

// A pass of the blended surfaces keeps the light and the depth of the view, and takes the light that they add as its second color where they draw it, cleared in the first such pass, for both eyes at once in a pass of two views. Its last pass resolves the samples of both.
void Renderer3D::State::beginBlendedPass(const View& view, DrawPass pass, bool clearsAdded, bool last, std::string_view label) {
    std::array<gpu::Device::ColorAttachment, 2> colors{};
    colors[0] = getViewColor(view, false, last, false);
    std::size_t count = 1;
    if (pass == DrawPass::Added) {
        const gpu::Device::Image added = view.eyeLayer == 0 ? view.stereoAdded.get() : view.target.getColorAttachment(1);
        colors[1] = {.image = added, .load = clearsAdded ? gpu::Device::Load::Clear : gpu::Device::Load::Keep, .clear = math::Color::transparent()};
        if (view.samples > 1 && !view.weighted && last) {
            colors[1].resolve = view.target.getTexture(1).getResource()->getImage();
        }

        count = 2;
    }

    const gpu::Device::DepthStencilAttachment depthAttachment = getViewDepth(view, false, last);
    composer.beginPass({.colors = std::span(colors.data(), count), .depthStencil = depthAttachment, .label = label, .views = getViews(view)});
    ++stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    device.getGpu().applyViewport(pixels);
    device.getGpu().applyScissor(pixels);
}

// The color of the pass of a view: cleared as the camera says in its first pass and kept in the passes after it, and with several samples, kept for the passes after it, and resolved into the image of the view at the end of its last pass or of a pass that the copy of its light reads, unless a pass of its own resolves them.
gpu::Device::ColorAttachment Renderer3D::State::getViewColor(const View& view, bool first, bool last, bool resolves) const {
    const Camera3D::Clear clear = view.camera.clear;
    const bool clearsColor = clear == Camera3D::Clear::Color || clear == Camera3D::Clear::Image || clear == Camera3D::Clear::Environment;
    const math::Color background = clearsColor ? getClearLight(view) : math::Color::transparent();
    const gpu::Device::Image image = view.eyeLayer == 0 ? view.stereoColor.get() : view.target.getColorAttachment(0);
    gpu::Device::ColorAttachment color{.image = image, .load = first && clear != Camera3D::Clear::None ? gpu::Device::Load::Clear : gpu::Device::Load::Keep, .clear = background};
    if (view.samples > 1 && !view.weighted && (last || resolves)) {
        color.store = last && view.target.getOptions().memoryless ? gpu::Device::Store::Discard : gpu::Device::Store::Store;
        color.resolve = view.target.getTexture().getResource()->getImage();
    }

    return color;
}

// The depth of the pass of a view, with the stencil of a view that holds one: cleared in its first pass unless the camera keeps it, and kept for the passes after it, for the pass of its surfaces without tone mapping and for a camera that clears nothing.
gpu::Device::DepthStencilAttachment Renderer3D::State::getViewDepth(const View& view, bool first, bool last) const {
    const bool keeps = view.camera.clear == Camera3D::Clear::None;
    gpu::Device::Image image = view.weighted ? view.sampleDepth.get() : view.target.getDepthAttachment();
    if (view.eyeLayer == 0) {
        image = view.stereoDepth.get();
    }

    gpu::Device::DepthStencilAttachment attachment{
        .image = image,
        .depthLoad = first && !keeps ? gpu::Device::Load::Clear : gpu::Device::Load::Keep,
        .depthStore = keeps || !last || view.untonedDraws > 0 ? gpu::Device::Store::Store : gpu::Device::Store::Discard,
        .clearDepth = depth.reversedDepth ? 0.0F : 1.0F,
    };
    if (view.stencilDepth) {
        attachment.stencilLoad = attachment.depthLoad;
        attachment.stencilStore = attachment.depthStore;
    }

    return attachment;
}

// A blended surface that writes no depth takes the weighted transparency of a view that weighs, while one that writes its depth, or whose alpha comes from the shadows that fall on it, which the revealage cannot read, needs its place in the order and draws sorted in the pass of the view, as wireframes do too, and as overlays do after the weighted surfaces.
bool Renderer3D::State::isWeighted(const View& view, const RenderWorld3D::Instances& instances, const Draw& draw, const Material3D& material) noexcept {
    const Material3D::Options& options = material.getOptions();
    return view.weighs && !showsPaths(view, draw, material) && draw.part != Part::Wireframe && options.toneMapped && getQueue(material) == Queue::Blend && getDrawQueue(draw) != Queue::Overlay && !isCloud(instances, draw) && !writesDepth(options) && !Material3D::isTransmissive(options) && options.model != Material3D::Model::ShadowOnly && RenderState::of(options).isDefault();
}

// A pass that names tags draws the submeshes whose material holds one of them.
bool Renderer3D::State::sharesTag(std::span<const std::string> tags, std::span<const std::string> wanted) noexcept {
    return std::ranges::any_of(tags, [wanted](const std::string& tag) { return std::ranges::find(wanted, tag) != wanted.end(); });
}

// A view that weighs blended surfaces keeps the images of its weighted transparency at its size, with images of its samples that live in the memory of the tiles of a tile GPU for the passes that resolve them. The second eye of a pair that draws in one pass of two views keeps none, since the images of the first hold a layer for each eye.
void Renderer3D::State::prepareTransparency(View& view) {
    if (view.eyeLayer == 1) {
        view.lightCopy = {};
        view.weightedSums = {};
        view.revealage = {};
        view.sumSamples = {};
        view.revealSamples = {};
        return;
    }

    gpu::Device& gpu = device.getGpu();
    const int layers = getViews(view);
    const gpu::Device::TextureType type = layers > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    if (view.transmits) {
        // The copy keeps a mip level down to one pixel where the device makes the smaller levels of the format of the view, and the shadows of a frame without an atlas read a stand-in of one texel, which no light reads.
        const bool levels = gpu.getCapabilities().getFormat(view.format).mipmaps;
        degradations.add(Degradation3D::Kind::TransmissionBlur, levels ? 0 : view.transmissiveDraws, deviceSupport.getReason(Degradation3D::Kind::TransmissionBlur), core::Log::Level::Info);
        const int count = levels ? static_cast<int>(std::bit_width(static_cast<unsigned>(std::max(view.width, view.height)))) : 1;
        const bool copyKept = view.lightCopy.isValid() && view.copyWidth == view.width && view.copyHeight == view.height && view.copyLevels == count && view.copyLayers == layers && view.copyFormat == view.format;
        if (!copyKept) {
            view.lightCopy = device.makeImage({.type = type, .width = view.width, .height = view.height, .layers = layers, .mipLevels = count, .format = view.format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-copy3d"});
            view.copyWidth = view.width;
            view.copyHeight = view.height;
            view.copyLevels = count;
            view.copyLayers = layers;
            view.copyFormat = view.format;
        }

        if (!shadowAtlas.isValid() && !shadowStandIn.isValid()) {
            shadowStandIn = device.makeImage({.width = 1, .height = 1, .format = *deviceSupport.getShadowFormat(), .kind = gpu::Device::ImageKind::DepthStencil, .label = "haylen-shadows3d-stand-in"});
        }

        prepareShadowSampler();
        prepareScaleShader();
        prepareScreenTexels();
    }

    if (view.weightedDraws == 0) {
        return;
    }

    if (!weightedShader) {
        weightedShader = shaders.get("weighted3d");
    }

    const bool kept = view.weightedSums.isValid() && view.weightedWidth == view.width && view.weightedHeight == view.height && view.weightedSamples == view.samples && view.weightedLayers == layers;
    if (kept) {
        return;
    }

    view.weightedWidth = view.width;
    view.weightedHeight = view.height;
    view.weightedSamples = view.samples;
    view.weightedLayers = layers;
    view.weightedSums = device.makeImage({.type = type, .width = view.width, .height = view.height, .layers = layers, .format = kSumsFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-weighted3d-sums"});
    view.revealage = device.makeImage({.type = type, .width = view.width, .height = view.height, .layers = layers, .format = kRevealageFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-weighted3d-revealage"});
    view.sumSamples = {};
    view.revealSamples = {};
    if (view.samples > 1) {
        view.sumSamples = device.makeImage({.width = view.width, .height = view.height, .sampleCount = view.samples, .format = kSumsFormat, .kind = gpu::Device::ImageKind::RenderTarget, .transient = true, .label = "haylen-weighted3d-sum-samples"});
        view.revealSamples = device.makeImage({.width = view.width, .height = view.height, .sampleCount = view.samples, .format = kRevealageFormat, .kind = gpu::Device::ImageKind::RenderTarget, .transient = true, .label = "haylen-weighted3d-reveal-samples"});
    }
}

// The weighted surfaces add their weighted light and alpha into the sums in one pass and multiply the revealage by 1 minus their alpha in another, in any order, both tested against the depth of the view without writing it, and both for the two eyes at once in passes of two views.
void Renderer3D::State::drawWeighted(const View& view) {
    gpu::Device& gpu = device.getGpu();
    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    const gpu::Device::DepthStencilAttachment depthAttachment = getViewDepth(view, false, false);
    const bool resolves = view.samples > 1;
    const RenderWorld3D::Instances instances = view.world->getInstances();

    const gpu::Device::ColorAttachment sums{.image = resolves ? view.sumSamples.get() : view.weightedSums.get(), .load = gpu::Device::Load::Clear, .store = resolves ? gpu::Device::Store::Discard : gpu::Device::Store::Store, .clear = math::Color::transparent(), .resolve = resolves ? view.weightedSums.get() : gpu::Device::Image{}};
    composer.beginPass({.colors = std::span(&sums, 1), .depthStencil = depthAttachment, .label = "haylen-weighted3d-sums-pass", .views = getViews(view)});
    ++stats.passes;
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    Applied added;
    for (const Draw& draw : view.draws) {
        const Material3D& material = getDrawMaterial(view, instances, draw);
        if (isWeighted(view, instances, draw, material)) {
            const MeshState meshState{.faces = material.getOptions().doubleSided ? Faces::Both : Faces::Front, .writesDepth = false, .alpha = AlphaDraw::Weighted};
            drawSurface(view, draw, meshState, added);
        }
    }

    composer.endPass();

    const gpu::Device::ColorAttachment revealed{.image = resolves ? view.revealSamples.get() : view.revealage.get(), .load = gpu::Device::Load::Clear, .store = resolves ? gpu::Device::Store::Discard : gpu::Device::Store::Store, .clear = math::Color::white(), .resolve = resolves ? view.revealage.get() : gpu::Device::Image{}};
    composer.beginPass({.colors = std::span(&revealed, 1), .depthStencil = depthAttachment, .label = "haylen-reveal3d-pass", .views = getViews(view)});
    ++stats.passes;
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    Applied multiplied;
    for (const Draw& draw : view.draws) {
        const Material3D& material = getDrawMaterial(view, instances, draw);
        if (isWeighted(view, instances, draw, material)) {
            drawRevealage(view, draw, multiplied, Revealed::Revealage);
        }
    }

    composer.endPass();
}

// The blended surfaces of a view whose antialiasing reads its reactive mask draw their alpha into it once the view drew its surfaces, the overlays aside, tested against the depth of its opaque surfaces in the G-buffer without writing it, so each pixel holds how much the blended surfaces in front of the opaque ones cover it. A material that keeps `reactive` off leaves its surfaces out, as do the surfaces without tone mapping, which join the image after the antialiasing.
void Renderer3D::State::drawReactive(const View& view) {
    if (!view.reactive.isValid()) {
        return;
    }

    gpu::Device& gpu = device.getGpu();
    const gpu::Device::ColorAttachment mask{.image = view.reactive.get(), .load = gpu::Device::Load::Clear, .store = gpu::Device::Store::Store, .clear = math::Color::transparent()};
    const gpu::Device::DepthStencilAttachment depthAttachment{.image = view.surfaceDepths[view.depthIndex].get(), .depthLoad = gpu::Device::Load::Keep, .depthStore = gpu::Device::Store::Store};
    composer.beginPass({.colors = std::span(&mask, 1), .depthStencil = depthAttachment, .label = "haylen-reactive3d-pass", .views = getViews(view)});
    ++stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    const RenderWorld3D::Instances instances = view.world->getInstances();
    Applied applied;
    for (const Draw& draw : view.draws) {
        if (isCloud(instances, draw)) {
            drawCloud(view, draw, getSplatLook(view), SplatDrawer3D::Part::Coverage, {.format = kRevealageFormat, .depthFormat = view.depthFormat});
            applied = {};
            continue;
        }

        const Material3D& material = getDrawMaterial(view, instances, draw);
        if (getQueue(material) == Queue::Blend && getDrawQueue(draw) != Queue::Overlay && material.getOptions().reactive && !isUntoned(material) && !showsPaths(view, draw, material)) {
            drawRevealage(view, draw, applied, Revealed::Reactive);
        }
    }

    composer.endPass();
}

// The transmissive surfaces of a view read the turn and the row of its camera, or of each eye in a pass of two views, and the size of the copy of its light.
void Renderer3D::State::applyTransmissionBlock(const View& view) {
    gpu::Device& gpu = device.getGpu();
    const std::array<float, 4> pixels{static_cast<float>(view.width), static_cast<float>(view.height), 0.0F, static_cast<float>(view.copyLevels)};
    if (view.eyeLayer == 0) {
        const View& second = views[*view.partner];
        const StereoTransmissionBlock block{.viewProjection = {view.viewProjection.values, second.viewProjection.values}, .depthRow = {view.block.depthRow, second.block.depthRow}, .pixels = pixels};
        gpu.applyUniforms(kTransmissionBlock, std::as_bytes(std::span(&block, 1)));
        return;
    }

    const TransmissionBlock block{.viewProjection = view.viewProjection.values, .depthRow = view.block.depthRow, .pixels = pixels};
    gpu.applyUniforms(kTransmissionBlock, std::as_bytes(std::span(&block, 1)));
}

// Draws the alpha of a blended surface into the revealage or the reactive mask with the variant of the revealage of its surface program.
void Renderer3D::State::drawRevealage(const View& view, const Draw& draw, Applied& applied, Revealed revealed) {
    gpu::Device& gpu = device.getGpu();
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const Mesh3D& mesh = instances.meshes[draw.place];
    const MeshData3D::Submesh& submesh = mesh.getSubmeshes(draw.level)[draw.submesh];
    const Material3D& material = getDrawMaterial(view, instances, draw);
    const std::optional<IndexRange> range = getIndexRange(mesh, submesh);
    if (!range) {
        return;
    }

    const std::uint64_t pipelineBits = getPipelineBits(mesh, material, false, false);
    const std::uint64_t bits = getRevealBits(mesh, material, pipelineBits) | getDrawBits(draw, mesh) | getViewBits(view);
    const gpu::Device::Pipeline pipeline = getRevealPipeline(getSurfaceShader(material), bits, mesh, view, revealed);
    if (pipeline != applied.pipeline) {
        if (waitsForPipeline(pipeline)) {
            return;
        }

        gpu.applyPipeline(pipeline);
        applyViewBlock(view);
        applied = {.pipeline = pipeline};
        ++stats.pipelineChanges;
    }

    gpu::Device::Bindings bindings;
    const int copies = bindMesh(bindings, mesh, material, buffers[view.buffer], getStream(view), draw, instances);
    bindLights(bindings, view, view.lightsBuffer);
    const Material3D::Options& options = material.getOptions();
    if (material.hasShader()) {
        bindMaterialTextures(bindings, material);
    } else if (readsBaseColor(bits)) {
        bindTexture(bindings, 0, options.baseColorTexture);
    }

    if ((bits & kExtensionsBit) != 0) {
        bindMaps(bindings, material);
    }

    if (bindings != applied.bindings) {
        gpu.applyBindings(bindings);
        applied.bindings = bindings;
    }

    if (applied.material != &material || applied.version != material.getVersion() || applied.clips != draw.clips) {
        applyMaterial(pipeline, material, getAlphaDraw(material.getOptions(), 1), view.alphaNoise, view, view.block.viewProjection, getDrawClip(view, instances, draw, material));
        applied.material = &material;
        applied.version = material.getVersion();
        applied.clips = draw.clips;
    }

    drawIndices(*range, copies, getViews(view) == 1);
    countDraw(static_cast<std::size_t>(copies) * (range->count / 3));
}

// The pipelines of the revealage live with the surface shader, one for each set of bits and count of samples, and multiply the revealage by 1 minus the alpha they draw, tested against the depth of the view without writing it. Those of the reactive mask draw one sample, since the depth of the G-buffer they test against holds one, and lay the alpha over what the mask holds, so it holds 1 minus the product of 1 minus the alpha of every surface.
gpu::Device::Pipeline Renderer3D::State::getRevealPipeline(const graphics::Shader& shader, std::uint64_t bits, const Mesh3D& mesh, const View& view, Revealed revealed) {
    const bool reactive = revealed == Revealed::Reactive;
    const int samples = reactive ? 1 : view.samples;
    const std::uint64_t key = getStateKey((reactive ? kReactiveKey : kRevealKey) | bits | (static_cast<std::uint64_t>(samples) << 21U), getViewState(view, {}));
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); found.isValid()) {
        return found;
    }

    const std::string name = getVariant(shader, bits, Pass::Reveal);
    const graphics::Shader::Program& program = shader.getProgram(device, name, getViews(view));
    const VertexInputs inputs = getVertexInputs(shader, name, mesh);
    using Factor = gpu::Device::BlendFactor;
    const Factor source = reactive ? Factor::One : Factor::Zero;
    const gpu::Device::ColorTarget color{.format = kRevealageFormat, .blend = {.enabled = true, .sourceColor = source, .destinationColor = Factor::OneMinusSourceColor, .sourceAlpha = source, .destinationAlpha = Factor::OneMinusSourceAlpha}};
    const bool doubleSided = ((bits >> 8U) & 1U) != 0;
    const gpu::Device::DepthStencil depthStencil{.format = view.depthFormat, .depthCompare = depth.reversedDepth ? gpu::Device::CompareFunction::Greater : gpu::Device::CompareFunction::Less, .depthWrite = false};
    graphics::GpuObject<gpu::Device::Pipeline> made = device.makePipeline({
        .program = program.program.get(),
        .buffers = std::span(inputs.layouts.data(), inputs.bufferCount),
        .attributes = std::span(inputs.attributes.data(), inputs.attributeCount),
        .indexType = mesh.getIndexType(),
        .colors = std::span(&color, 1),
        .depthStencil = depthStencil,
        .cullMode = doubleSided ? gpu::Device::CullMode::None : gpu::Device::CullMode::Back,
        .frontFace = getFrontFace(bits),
        .sampleCount = samples,
        .compileQueue = &device.getPipelineQueue(),
        .label = reactive ? "haylen-reactive3d" : "haylen-reveal3d",
    });
    return keepPipeline(shader, key, program, std::move(made));
}

// Copies the light of the view, resolved into one sample, into the copy that transmissive surfaces read, both eyes at once in a pass of two views, and fills its smaller mip levels, which blur it for rough surfaces.
void Renderer3D::State::copyLight(const View& view) {
    if (view.weighted) {
        resolveView(view, 0);
    }

    const int passViews = getViews(view);
    const ScaleBlock block{.settings = {1.0F, 1.0F, 1.0F, 0.0F}, .size = {1.0F / static_cast<float>(view.width), 1.0F / static_cast<float>(view.height), 0.0F, 0.0F}};
    gpu::Device::Bindings bindings;
    bindings.textures[0] = view.eyeLayer == 0 ? view.stereoColor.get() : view.target.getTexture().getResource()->getImage();
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(device, *scaleShader, 0, "scale3d", {}, view.format, gpu::Device::ColorMask::All, passViews);
    const gpu::Device::ColorAttachment color{.image = view.lightCopy.get(), .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(device, composer, color, view.width, view.height, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-copy3d-pass", passViews);
    ++stats.passes;
    if (view.copyLevels > 1) {
        device.getGpu().generateMipmaps(view.lightCopy.get());
    }
}

// Lays the weighted average of the light of the weighted surfaces over the view, premultiplied by the share of each pixel that they cover, into every sample of the view, or over both eyes at once in a pass of two views, with the depth of the view that the overlays after it draw with.
void Renderer3D::State::layWeighted(const View& view) {
    gpu::Device& gpu = device.getGpu();
    const bool adds = view.blendsAdded;
    const bool stereo = view.eyeLayer == 0;
    const std::uint64_t key = static_cast<std::uint64_t>(view.format) | (static_cast<std::uint64_t>(view.samples) << 8U) | (adds ? 1ULL << 16U : 0U) | (stereo ? 1ULL << 17U : 0U) | (view.stencilDepth ? 1ULL << 18U : 0U);
    gpu::Device::Pipeline pipeline = weightedShader->findPipeline(key);
    if (!pipeline.isValid()) {
        using Factor = gpu::Device::BlendFactor;
        const gpu::Device::ColorTarget color{.format = view.format, .blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha}};
        const std::array<gpu::Device::ColorTarget, 2> colors{color, color};
        const gpu::Device::DepthStencil depthStencil{.format = view.depthFormat, .depthCompare = gpu::Device::CompareFunction::Always, .depthWrite = false};
        std::array<std::string_view, 2> features{};
        std::size_t count = 0;
        if (adds) {
            features[count++] = "additive";
        }

        if (stereo) {
            features[count++] = "stereo";
        }

        const std::optional<std::string> name = weightedShader->findVariant("weighted3d", std::span(features).first(count));
        const graphics::Shader::Program& program = weightedShader->getProgram(device, name.value(), getViews(view));
        pipeline = weightedShader->keepPipeline(key, device.makePipeline({.program = program.program.get(), .colors = std::span(colors.data(), adds ? 2 : 1), .depthStencil = depthStencil, .sampleCount = view.samples, .label = "haylen-weighted3d"}));
    }

    gpu.applyPipeline(pipeline);
    gpu::Device::Bindings bindings;
    const gpu::Device::Sampler nearest = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    bindings.textures[0] = view.weightedSums.get();
    bindings.textures[1] = view.revealage.get();
    bindings.samplers[0] = nearest;
    bindings.samplers[1] = nearest;
    gpu.applyBindings(bindings);
    const TurnBlock turn{.turn = {kIdentity[0], kIdentity[1], kIdentity[4], kIdentity[5]}};
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.draw(0, 3, 1);
    ++stats.drawCalls;
}

// The state that a surface draws with in the pass of the view, where one that drew its depth before draws only where that depth is its own, and an overlay draws over every surface.
Renderer3D::State::MeshState Renderer3D::State::getMeshState(const View& view, const Draw& draw, const Material3D& material, bool adds) noexcept {
    const Material3D::Options& options = material.getOptions();
    if (isCap(draw)) {
        const bool faces = draw.part == Part::CapFace;
        return {.faces = faces ? Faces::Front : Faces::Both, .writesDepth = faces, .alpha = getAlphaDraw(options, view.samples, draw.clips != 0), .render = getDrawState(draw, material)};
    }

    const Queue queue = getDrawQueue(draw);
    MeshState meshState{.faces = options.doubleSided ? Faces::Both : Faces::Front, .writesDepth = writesDepth(options), .alpha = getAlphaDraw(options, view.samples, draw.clips != 0 && !adds), .adds = adds, .render = RenderState::of(options)};
    if (queue == Queue::Overlay) {
        meshState.depthTest = DepthTest::Always;
        meshState.writesDepth = false;
    } else if (view.prepassed && queue == Queue::Opaque && meshState.writesDepth && !testsStencil(view, material)) {
        meshState.depthTest = DepthTest::Equal;
        meshState.writesDepth = false;
    }

    return meshState;
}

// The features of the program that a surface draws its color with in a view, which the shadows and the light of the screen of the view pick beside its mesh and its material. The programs of the transmissive, the soft and the added surfaces cut by themselves, so they take no mask for the clip planes.
std::uint64_t Renderer3D::State::getColorBits(const View& view, const Draw& draw, const Mesh3D& mesh, const Material3D& material, bool adds) const {
    const View& leader = views[view.leader];
    const bool transmits = view.transmits && Material3D::isTransmissive(material.getOptions());
    std::uint64_t bits = getPipelineBits(mesh, material, leader.shadows.hasTiles(), transmits) | getDrawBits(draw, mesh) | getViewBits(view);
    if (!transmits && !adds && !isSoft(material)) {
        bits |= getCutBits(draw);
    }

    if ((bits & kLitBit) != 0 && readsScreenLight(view)) {
        bits |= kOcclusionBit;
    }

    const bool plain = (bits & (kSimpleBit | kDisplayBit)) != 0;
    const bool extended = material.hasShader() ? (bits & kLitBit) != 0 : material.hasExtensions() && (!plain || (bits & kMapsBit) != 0);
    if (extended) {
        bits |= kExtensionsBit;
    }

    if (isSoft(material)) {
        bits |= kSoftBit;
    }

    if ((bits & kShadowBit) != 0) {
        bits |= (leader.shadows.pcss ? kPcssBit : 0U) | (leader.shadows.moments ? kMomentsBit : 0U);
    }

    return bits;
}

// The caps draw before every surface of the view and leave its stencil as they found it, 0, so a material with a stencil never meets their count.
void Renderer3D::State::drawCaps(const View& view, Applied& applied) {
    const RenderWorld3D::Instances instances = view.world->getInstances();
    for (const Draw& draw : view.capDraws) {
        const Material3D& material = getDrawMaterial(view, instances, draw);
        drawSurface(view, draw, material, getMeshState(view, draw, material, false), applied);
    }
}

// Draws a submesh of the view with the mesh program in the state, applying only what the draw before it did not.
void Renderer3D::State::drawSurface(const View& view, const Draw& draw, const MeshState& meshState, Applied& applied) {
    drawSurface(view, draw, getDrawMaterial(view, view.world->getInstances(), draw), meshState, applied);
}

void Renderer3D::State::drawSurface(const View& view, const Draw& draw, const Material3D& material, const MeshState& meshState, Applied& applied) {
    const bool joins = getViews(view) == 1;
    if (joins && draw.follows) {
        return;
    }

    gpu::Device& gpu = device.getGpu();
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const Mesh3D& mesh = getDrawMesh(instances, draw);
    const MeshData3D::Submesh& submesh = mesh.getSubmeshes(draw.level)[draw.submesh];
    const std::optional<IndexRange> range = getIndexRange(mesh, submesh);
    if (!range) {
        return;
    }

    const View& leader = views[view.leader];
    const bool transmits = view.transmits && Material3D::isTransmissive(material.getOptions());
    checkCoordinates(mesh, material);
    const std::uint64_t bits = getColorBits(view, draw, mesh, material, meshState.adds);

    // The blocks of the view and the material and the bindings go again with every pipeline, since a device may lose them with the pipeline before.
    const gpu::Device::Pipeline pipeline = getMeshPipeline(getSurfaceShader(material), meshState, bits, mesh, view);
    if (pipeline != applied.pipeline) {
        if (waitsForPipeline(pipeline)) {
            return;
        }

        gpu.applyPipeline(pipeline);
        if (meshState.steady) {
            gpu.applyUniforms(kViewBlock, std::as_bytes(std::span(&view.steadyBlock, 1)));
        } else {
            applyViewBlock(view);
        }

        if (transmits) {
            applyTransmissionBlock(view);
        }

        applied = {.pipeline = pipeline};
        ++stats.pipelineChanges;
    }

    applyStencilReference(view, draw, material, applied);
    gpu::Device::Bindings bindings;
    const int copies = bindMesh(bindings, mesh, material, buffers[view.buffer], getStream(view), draw, instances, joins);
    const ReflectionEnvironment* reflection = findReflectionEnvironment(view, material);
    bindLights(bindings, view, reflection != nullptr ? reflection->buffer : view.lightsBuffer);
    const gpu::Device::Sampler clusterSampler = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    if ((bits & kLitBit) != 0 && deviceSupport.getTier() == Tier3D::Modern) {
        bindings.storageBuffers[kLightRecordsStorage] = view.lightRecordsBuffer.getGpuBuffer();
        bindings.storageBuffers[kClusterWordsStorage] = view.clusterBuffer.getGpuBuffer();
        bindings.storageBuffers[kLtcStorage] = ltcBuffer.getGpuBuffer();
    } else if ((bits & kLitBit) != 0) {
        bindings.textures[kLightDataSlot] = view.lightImage.get();
        bindings.samplers[kLightSamplerSlot] = clusterSampler;
    }

    if ((bits & (kLitBit | kDisplayBit)) != 0) {
        bindings.samplers[kLinearSamplerSlot] = linearSampler;
        if (reflection != nullptr) {
            bindings.textures[kEnvironmentSlot] = reflection->bake->cube;
        } else {
            bindings.textures[kEnvironmentSlot] = view.environment ? view.environment->cube : device.getWhiteTexture(gpu::Device::TextureType::Cube).getResource()->getImage();
        }
    }

    if ((bits & kLitBit) != 0) {
        bindings.textures[kLightLayersSlot] = lightLayers.getImage();
    }

    if ((bits & kLitBit) != 0 && !transmits) {
        const gpu::Device::Image layers = decalAtlas.getImage();
        bindings.textures[kDecalLayersSlot] = layers.isValid() ? layers : device.getWhiteTexture(gpu::Device::TextureType::Array).getResource()->getImage();
    }

    const Material3D::Options& options = material.getOptions();
    if (material.hasShader()) {
        bindMaterialTextures(bindings, material);
    } else if (readsBaseColor(bits)) {
        bindTexture(bindings, 0, options.baseColorTexture);
    }

    if ((bits & kDisplayBit) != 0) {
        bindTexture(bindings, kMatcapSlot, options.matcapTexture);
        if ((bits & kMapsBit) != 0) {
            bindTexture(bindings, kNormalTextureSlot, options.normalTexture);
        }
    } else if (readsSurfaceTextures(bits)) {
        const std::array<const graphics::Texture*, kSurfaceTextures> surfaceTextures{&options.metallicRoughnessTexture, &options.normalTexture, &options.occlusionTexture, &options.emissiveTexture};
        for (std::size_t index = 0; index < surfaceTextures.size(); ++index) {
            bindTexture(bindings, index + 1, *surfaceTextures[index]);
        }
    }

    if ((bits & kExtensionsBit) != 0 && !material.hasShader()) {
        bindMaps(bindings, material);
    }

    // A view of a group camera reads the shadows block of the view that leads the group. The search for the casters of the percentage-closer filters reads the depths of the atlas one by one through the sampler of single texels, and the variance filters blend the moments through the sampler that blends texels.
    if ((bits & kShadowBit) != 0) {
        const gpu::Device::Image atlas = shadowAtlas.isValid() ? shadowAtlas.getResource()->getImage() : shadowStandIn.get();
        bindings.uniformBuffers[kShadowsBlock] = {.buffer = leader.shadowsBuffer.getGpuBuffer()};
        bindings.textures[kShadowSlot] = atlas;
        bindings.samplers[kShadowSlot] = shadowSampler.get();
        bindings.textures[kShadowDepthsSlot] = atlas;
        bindings.samplers[kNearestSamplerSlot] = clusterSampler;
    }

    // The images of the light of the screen read through the sampler of single texels, and one that no effect of the view writes is a texel, or an array of a texel for each eye in a pass of two views. The images tell the surfaces of the G-buffer, so a surface that stays out of it, such as a blended one, takes its whole light instead of the shadows and the reflections of the surface behind it.
    if ((bits & kOcclusionBit) != 0) {
        const bool stereo = (bits & kStereoBit) != 0;
        const bool measured = getDrawQueue(draw) <= Queue::Mask;
        const gpu::Device::Image black = stereo ? blackLayers.get() : blackTexel.get();
        const gpu::Device::Image white = stereo ? whiteLayers.get() : whiteTexel.get();
        bindings.textures[kOcclusionSlot] = measured && view.occlusion.isValid() ? view.occlusion.get() : white;
        bindings.samplers[kNearestSamplerSlot] = clusterSampler;
        bindings.textures[kReflectionsSlot] = measured && view.reflections.isValid() ? view.reflections.get() : black;
        bindings.textures[kIndirectSlot] = measured && view.indirect.isValid() ? view.indirect.get() : black;
    }

    // A soft surface reads the depth and the normals of the G-buffer through the sampler of single texels.
    if ((bits & kSoftBit) != 0) {
        bindings.textures[kViewDepthSlot] = view.surfaceDepths[view.depthIndex].get();
        bindings.textures[kViewNormalsSlot] = view.surfaceNormals.get();
        bindings.samplers[kViewDepthSamplerSlot] = clusterSampler;
    }

    // A transmissive surface reads the depth of the G-buffer through the sampler of single texels, and the copy of the light of the view with its mip levels.
    if (transmits) {
        bindings.textures[kViewDepthSlot] = view.surfaceDepths[view.depthIndex].get();
        bindings.textures[kCopySlot] = view.lightCopy.get();
        bindings.samplers[kCopySamplerSlot] = device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = true});
    }

    if (bindings != applied.bindings) {
        gpu.applyBindings(bindings);
        applied.bindings = bindings;
    }

    const Receiver receiver = getReceiver(instances, draw.place, view.receiverLayers);
    if (applied.material != &material || applied.version != material.getVersion() || applied.receiver != receiver || applied.fade != draw.fade || applied.clips != draw.clips) {
        applyMaterial(pipeline, material, meshState.alpha, view.alphaNoise, view, meshState.steady ? view.steadyBlock.viewProjection : view.block.viewProjection, getDrawClip(view, instances, draw, material), {}, receiver, std::nullopt, draw.fade);
        applied.material = &material;
        applied.version = material.getVersion();
        applied.receiver = receiver;
        applied.fade = draw.fade;
        applied.clips = draw.clips;
    }

    if (view.cells) {
        scissorCell(view, instances, draw);
    }

    drawRange(getStream(view), draw, *range, copies, joins);
}

// The vertex buffers of a mesh and the attributes of a program that read them, and after them the stream of the records of the instances, which steps once for each instance, as the pipeline of a draw of the mesh takes them.
Renderer3D::State::VertexInputs Renderer3D::State::getVertexInputs(const graphics::Shader& shader, std::string_view program, const Mesh3D& mesh, bool contourNormals) const {
    VertexInputs inputs;
    const std::span<const int> strides = mesh.getStrides();
    for (std::size_t buffer = 0; buffer < strides.size(); ++buffer) {
        inputs.layouts[buffer] = {.stride = strides[buffer]};
    }

    // The normals of a contour take the place of those of its mesh, in the buffer after its own.
    std::size_t records = strides.size();
    if (contourNormals) {
        inputs.layouts[records] = {.stride = Mesh3D::kContourNormalStride};
        inputs.attributes[inputs.attributeCount++] = {.location = shader.findAttribute(device, program, "normal").value(), .buffer = static_cast<int>(records), .offset = 0, .format = Mesh3D::kContourNormalFormat};
        ++records;
    }

    // A shader that takes the feature reads the barycentric coordinates from the buffer of their own, which `bindMesh` binds for every draw of its materials, so a program that reads them takes the feature.
    const std::vector<std::string_view> features = shader.getFeatures();
    const std::optional<int> barycentric = shader.findAttribute(device, program, Material3D::kBarycentricFeature);
    if (std::ranges::find(features, Material3D::kBarycentricFeature) != features.end()) {
        inputs.layouts[records] = {.stride = Mesh3D::kBarycentricStride};
        if (barycentric) {
            inputs.attributes[inputs.attributeCount++] = {.location = *barycentric, .buffer = static_cast<int>(records), .offset = 0, .format = Mesh3D::kBarycentricFormat};
        }

        ++records;
    } else if (barycentric) {
        throw std::invalid_argument(std::format("The shader \"{}\" reads the attribute \"barycentric\" without the feature that binds it. Write \"(barycentric)\" in each of its \"@variants\" lines.", shader.getName()));
    }

    // A raw shader reads the attributes it declares, which the mesh has to give, while a surface reads the second texture coordinates of a mesh without them from its first ones.
    const bool sharesCoordinates = !mesh.has(MeshData3D::Semantic::Uv1) && getProgram(shader) == Material3D::kSurfaceProgram;
    for (const auto& [semantic, name] : kInputs) {
        const bool shared = semantic == MeshData3D::Semantic::Uv1 && sharesCoordinates;
        const bool replaced = semantic == MeshData3D::Semantic::Normal && contourNormals;
        if (!mesh.has(semantic) && !shared && !replaced && shader.findAttribute(device, program, name).has_value()) {
            throw std::invalid_argument(std::format("The shader \"{}\" reads the attribute \"{}\", which the mesh lacks. Read only the attributes that the mesh has, or give the mesh that attribute.", shader.getName(), name));
        }
    }

    for (const Mesh3D::Attribute& attribute : mesh.getAttributes()) {
        const auto input = std::ranges::find(kInputs, attribute.semantic, &std::pair<MeshData3D::Semantic, std::string_view>::first);
        if (input == kInputs.end() || (attribute.semantic == MeshData3D::Semantic::Normal && contourNormals)) {
            continue;
        }

        if (const std::optional<int> location = shader.findAttribute(device, program, input->second)) {
            inputs.attributes[inputs.attributeCount++] = {.location = *location, .buffer = attribute.buffer, .offset = attribute.offset, .format = attribute.format};
        }

        const std::optional<int> second = attribute.semantic == MeshData3D::Semantic::Uv0 && sharesCoordinates ? shader.findAttribute(device, program, "uv1") : std::nullopt;
        if (second) {
            inputs.attributes[inputs.attributeCount++] = {.location = *second, .buffer = attribute.buffer, .offset = attribute.offset, .format = attribute.format};
        }
    }

    const auto recordsBuffer = static_cast<int>(records);
    inputs.bufferCount = records + 1;
    if (deviceSupport.getTier() == Tier3D::Modern) {
        inputs.layouts[records] = {.stride = static_cast<int>(kInstanceIndexSize), .perInstance = true};
        if (const std::optional<int> location = shader.findAttribute(device, program, kInstanceIndexInput)) {
            inputs.attributes[inputs.attributeCount++] = {.location = *location, .buffer = recordsBuffer, .offset = 0, .format = gpu::Device::VertexFormat::UInt};
        }

        return inputs;
    }

    const bool shells = std::ranges::find(features, Material3D::kShellsFeature) != features.end();
    inputs.layouts[records] = {.stride = static_cast<int>(shells ? sizeof(ShellRecord) : kInstanceRecordSize), .perInstance = true};
    for (std::size_t row = 0; row < kInstanceInputs.size(); ++row) {
        if (const std::optional<int> location = shader.findAttribute(device, program, kInstanceInputs[row])) {
            inputs.attributes[inputs.attributeCount++] = {.location = *location, .buffer = recordsBuffer, .offset = static_cast<int>(row * 16), .format = gpu::Device::VertexFormat::Float4};
        }
    }

    if (const std::optional<int> location = shader.findAttribute(device, program, kLinksInput)) {
        inputs.attributes[inputs.attributeCount++] = {.location = *location, .buffer = recordsBuffer, .offset = static_cast<int>(kInstanceInputs.size() * 16), .format = gpu::Device::VertexFormat::Float4};
    }

    if (const std::optional<int> location = shader.findAttribute(device, program, kShellInput)) {
        inputs.attributes[inputs.attributeCount++] = {.location = *location, .buffer = recordsBuffer, .offset = static_cast<int>(kInstanceRecordSize), .format = gpu::Device::VertexFormat::Float};
    }

    return inputs;
}

// The pipelines of the views live with the surface shader, one for each state, set of pipeline bits, count of samples and format, since the bits name the layout of the vertices that the attributes of a mesh give.
gpu::Device::Pipeline Renderer3D::State::getMeshPipeline(const graphics::Shader& shader, const MeshState& meshState, std::uint64_t bits, const Mesh3D& mesh, const View& view) {
    const int samples = view.samples;
    const gpu::Device::PixelFormat format = meshState.alpha == AlphaDraw::Weighted ? kSumsFormat : view.format;
    const std::uint64_t stateBits = static_cast<std::uint64_t>(meshState.faces) | (meshState.writesDepth ? 1ULL << 2U : 0U) | (static_cast<std::uint64_t>(meshState.depthTest) << 3U) | (static_cast<std::uint64_t>(meshState.alpha) << 5U);
    RenderState render = getViewState(view, meshState.render);
    render.coarse = shadesCoarsely(view, meshState, bits);
    const std::uint64_t key = getStateKey(bits | (static_cast<std::uint64_t>(samples) << 21U) | (static_cast<std::uint64_t>(format) << 32U) | (stateBits << 42U) | (meshState.adds ? kAddsKey : 0U), render);
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); found.isValid()) {
        return found;
    }

    const std::string name = getVariant(shader, bits & kMeshVariantBits, meshState.adds ? Pass::Additive : Pass::View);
    const graphics::Shader::Program& program = shader.getProgram(device, name, (bits & kStereoBit) != 0 ? gpu::Device::kMultiviewViews : 1);
    const VertexInputs inputs = getVertexInputs(shader, name, mesh, (bits & kContourNormalsBit) != 0);

    // A blended surface draws premultiplied over what lies behind it, or adds its weighted light and alpha to the sums of weighted transparency. A masked surface with several samples writes its color to the samples that its alpha covers, which the device picks by the alpha, and the alpha of those samples takes it over what they held. The light that a blended surface adds takes the same blending in the second color of a pass that keeps it, so a device without blending of its own for each color draws it too.
    using Factor = gpu::Device::BlendFactor;
    std::array<gpu::Device::ColorTarget, 2> colors{};
    gpu::Device::ColorTarget& color = colors[0];
    color.format = format;
    if (meshState.alpha == AlphaDraw::Blend) {
        color.blend = getBlend(render);
    } else if (meshState.alpha == AlphaDraw::Coverage) {
        color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::Zero, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha};
    } else if (meshState.alpha == AlphaDraw::Weighted) {
        color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::One, .sourceAlpha = Factor::One, .destinationAlpha = Factor::One};
    }

    if (meshState.alpha != AlphaDraw::Weighted) {
        color.writeMask = render.marks ? gpu::Device::ColorMask::None : getWriteMask(render.colorWrite);
    }

    colors[1] = color;
    using Compare = gpu::Device::CompareFunction;
    gpu::Device::DepthStencil depthStencil = getDepthState(render);
    depthStencil.depthWrite = meshState.writesDepth;
    if (meshState.depthTest == DepthTest::Always) {
        depthStencil.depthCompare = Compare::Always;
    } else if (meshState.depthTest == DepthTest::Equal) {
        depthStencil.depthCompare = depth.reversedDepth ? Compare::GreaterEqual : Compare::LessEqual;
    } else if (meshState.depthTest == DepthTest::Exact) {
        depthStencil.depthCompare = Compare::Equal;
    }

    constexpr std::array<gpu::Device::CullMode, 3> kCullModes{gpu::Device::CullMode::None, gpu::Device::CullMode::Back, gpu::Device::CullMode::Front};
    graphics::GpuObject<gpu::Device::Pipeline> made = device.makePipeline({
        .program = program.program.get(),
        .buffers = std::span(inputs.layouts.data(), inputs.bufferCount),
        .attributes = std::span(inputs.attributes.data(), inputs.attributeCount),
        .indexType = mesh.getIndexType(),
        .colors = std::span(colors.data(), meshState.adds ? 2 : 1),
        .depthStencil = depthStencil,
        .cullMode = kCullModes[static_cast<std::size_t>(meshState.faces)],
        .frontFace = getFrontFace(bits),
        .sampleCount = samples,
        .alphaToCoverage = meshState.alpha == AlphaDraw::Coverage,
        .coarseShading = render.coarse,
        .compileQueue = &device.getPipelineQueue(),
        .label = "haylen-mesh3d",
    });
    return keepPipeline(shader, key, program, std::move(made));
}

// A pipeline of a render state that differs from the default takes a key that the renderer hands out once for each key and state, past every other key of the pipelines of a shader, so the shaders keep their pipelines under keys of one number.
std::uint64_t Renderer3D::State::getStateKey(std::uint64_t key, const RenderState& render) {
    if (render.isDefault()) {
        return key;
    }

    const auto [found, made] = stateKeys.try_emplace(StateKey{.key = key, .state = render}, kStateKey | stateKeys.size());
    return found->second;
}

std::size_t Renderer3D::State::StateKeyHash::operator()(const StateKey& entry) const noexcept {
    const RenderState& render = entry.state;
    const Material3D::BlendEquation& equation = render.equation;
    std::uint64_t digest = fold(entry.key, static_cast<std::uint64_t>(render.blend) | (static_cast<std::uint64_t>(render.depthTest) << 8U) | (static_cast<std::uint64_t>(getWriteMask(render.colorWrite)) << 16U) | (render.stencilDepth ? 1ULL << 24U : 0U) | (render.coarse ? 1ULL << 25U : 0U) | (render.marks ? 1ULL << 26U : 0U));
    digest = fold(digest, static_cast<std::uint64_t>(equation.colorOperation) | (static_cast<std::uint64_t>(equation.sourceColor) << 8U) | (static_cast<std::uint64_t>(equation.destinationColor) << 16U) | (static_cast<std::uint64_t>(equation.alphaOperation) << 24U) | (static_cast<std::uint64_t>(equation.sourceAlpha) << 32U) | (static_cast<std::uint64_t>(equation.destinationAlpha) << 40U));
    digest = fold(fold(digest, std::bit_cast<std::uint32_t>(render.depthBias)), std::bit_cast<std::uint32_t>(render.depthBiasSlope));
    if (render.stencil) {
        const Material3D::Stencil& stencil = *render.stencil;
        digest = fold(digest, foldStencilFace(stencil.front) | (static_cast<std::uint64_t>(stencil.readMask) << 16U) | (static_cast<std::uint64_t>(stencil.writeMask) << 24U) | (1ULL << 32U));
        digest = stencil.back ? fold(digest, foldStencilFace(*stencil.back)) : digest;
    }

    return static_cast<std::size_t>(digest);
}

// The test and the operations of a face as one number, of three bits each.
std::uint64_t Renderer3D::State::foldStencilFace(const gpu::Device::StencilFace& face) noexcept {
    return static_cast<std::uint64_t>(face.compare) | (static_cast<std::uint64_t>(face.fail) << 3U) | (static_cast<std::uint64_t>(face.depthFail) << 6U) | (static_cast<std::uint64_t>(face.pass) << 9U);
}

// Every pipeline of a view that holds a stencil draws into its format, and a surface tests its stencil only there.
Renderer3D::State::RenderState Renderer3D::State::getViewState(const View& view, const RenderState& render) noexcept {
    RenderState drawn = render;
    drawn.stencilDepth = view.stencilDepth;
    if (!view.stencilDepth) {
        drawn.stencil.reset();
    }

    return drawn;
}

bool Renderer3D::State::testsStencil(const View& view, const Material3D& material) noexcept {
    return view.stencilDepth && material.getOptions().stencil.has_value();
}

// The reference of a stencil goes with every pipeline, as the blocks of a draw do, and with every draw whose material names another.
void Renderer3D::State::applyStencilReference(const View& view, const Draw& draw, const Material3D& material, Applied& applied) {
    if (isCap(draw)) {
        applyStencilReference(0, applied);
    } else if (testsStencil(view, material)) {
        applyStencilReference(material.getOptions().stencil->reference, applied);
    }
}

void Renderer3D::State::applyStencilReference(std::uint8_t reference, Applied& applied) {
    if (applied.stencilReference != reference) {
        device.getGpu().applyStencilReference(reference);
        applied.stencilReference = reference;
    }
}

// The test of depth of a material compares the nearness that it names, which the reversed depth of a device turns around, and its bias moves the surface toward the camera, which raises a reversed depth and lowers a plain one. Its stencil goes as the material gives it, with the back faces as the front ones unless they have their own.
gpu::Device::DepthStencil Renderer3D::State::getDepthState(const RenderState& render) const noexcept {
    using Compare = gpu::Device::CompareFunction;
    using Test = Material3D::DepthTest;
    const bool reversed = depth.reversedDepth;
    Compare compare = Compare::Always;
    switch (render.depthTest) {
    case Test::Nearer:
        compare = reversed ? Compare::Greater : Compare::Less;
        break;
    case Test::NearerOrEqual:
        compare = reversed ? Compare::GreaterEqual : Compare::LessEqual;
        break;
    case Test::Equal:
        compare = Compare::Equal;
        break;
    case Test::Farther:
        compare = reversed ? Compare::Less : Compare::Greater;
        break;
    case Test::FartherOrEqual:
        compare = reversed ? Compare::LessEqual : Compare::GreaterEqual;
        break;
    case Test::NotEqual:
        compare = Compare::NotEqual;
        break;
    case Test::Always:
        compare = Compare::Always;
        break;
    case Test::Never:
        compare = Compare::Never;
        break;
    }

    const float toward = reversed ? 1.0F : -1.0F;
    gpu::Device::DepthStencil depthStencil{.format = render.stencilDepth ? deviceSupport.getStencilDepthFormat() : deviceSupport.getDepthFormat(), .depthCompare = compare, .depthBias = render.depthBias * toward, .depthBiasSlope = render.depthBiasSlope * toward};
    if (render.stencil) {
        const Material3D::Stencil& stencil = *render.stencil;
        depthStencil.stencilEnabled = true;
        depthStencil.stencilFront = stencil.front;
        depthStencil.stencilBack = stencil.back.value_or(stencil.front);
        depthStencil.stencilReadMask = stencil.readMask;
        depthStencil.stencilWriteMask = stencil.writeMask;
    }

    return depthStencil;
}

// A blended surface hands the blend its light multiplied by its alpha. Over it keeps what its alpha leaves of what lies behind, added and taken away it leaves the alpha behind as it is, multiplied it scales what lies behind by its color where its alpha covers it, and premultiplied it blends as over, since its light already carries its alpha.
gpu::Device::Blend Renderer3D::State::getBlend(const RenderState& render) noexcept {
    using Factor = gpu::Device::BlendFactor;
    using Operation = gpu::Device::BlendOperation;
    switch (render.blend) {
    case Material3D::Blend::Normal:
    case Material3D::Blend::Premultiplied:
        break;
    case Material3D::Blend::Additive:
        return {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::One, .sourceAlpha = Factor::Zero, .destinationAlpha = Factor::One};
    case Material3D::Blend::Subtractive:
        return {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::One, .colorOperation = Operation::ReverseSubtract, .sourceAlpha = Factor::Zero, .destinationAlpha = Factor::One};
    case Material3D::Blend::Multiply:
        return {.enabled = true, .sourceColor = Factor::DestinationColor, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::Zero, .destinationAlpha = Factor::One};
    case Material3D::Blend::Custom: {
        const Material3D::BlendEquation& equation = render.equation;
        return {.enabled = true, .sourceColor = equation.sourceColor, .destinationColor = equation.destinationColor, .colorOperation = equation.colorOperation, .sourceAlpha = equation.sourceAlpha, .destinationAlpha = equation.destinationAlpha, .alphaOperation = equation.alphaOperation};
    }
    }

    return {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha};
}

gpu::Device::ColorMask Renderer3D::State::getWriteMask(Material3D::ColorWrite write) noexcept {
    using Mask = gpu::Device::ColorMask;
    const unsigned bits = (write.red ? static_cast<unsigned>(Mask::Red) : 0U) | (write.green ? static_cast<unsigned>(Mask::Green) : 0U) | (write.blue ? static_cast<unsigned>(Mask::Blue) : 0U) | (write.alpha ? static_cast<unsigned>(Mask::Alpha) : 0U);
    return static_cast<Mask>(bits);
}

// The pipelines of the G-buffer live with the surface shader, one for each set of surface bits, and draw the folded normal and the roughness with depth, one sample each, and the motion into a second image where the bits ask for it. Those of the depth prepass of a view draw depth alone into the samples and the format of the view, one for each set of surface bits, samples and format.
gpu::Device::Pipeline Renderer3D::State::getSurfacePipeline(const graphics::Shader& shader, std::uint64_t bits, const Mesh3D& mesh, const View& view, bool prepass, bool adds, const RenderState& render) {
    // The depth passes take the test and the bias of the depth of the material and its stencil, so the depth they write is the one that its color pass tests, and none of its blending or channels. The stencil of the view changes only where the color of the surface draws, so the depth that comes first leaves it.
    RenderState depthState = getViewState(view, {.depthTest = render.depthTest, .depthBias = render.depthBias, .depthBiasSlope = render.depthBiasSlope, .stencil = render.stencil, .marks = render.marks});
    if (prepass && depthState.stencil) {
        depthState.stencil->writeMask = 0;
    }

    const std::uint64_t plain = prepass ? kPrepassKey | bits | (static_cast<std::uint64_t>(view.samples) << 23U) | (static_cast<std::uint64_t>(view.format) << 32U) | (adds ? kAddsKey : 0U) : kSurfaceKey | bits;
    const std::uint64_t key = getStateKey(plain, depthState);
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); found.isValid()) {
        return found;
    }

    const std::string name = getVariant(shader, bits & ~(kLayoutBits | kContourNormalsBit), Pass::Surfaces);
    const graphics::Shader::Program& program = shader.getProgram(device, name, (bits & kStereoBit) != 0 ? gpu::Device::kMultiviewViews : 1);
    const VertexInputs inputs = getVertexInputs(shader, name, mesh, (bits & kContourNormalsBit) != 0);
    std::array<gpu::Device::ColorTarget, 2> colors{{{.format = ViewEffect3D::kNormalsFormat}, {.format = ViewEffect3D::kMotionFormat}}};
    std::size_t count = (bits & kMotionBit) != 0 ? 2 : 1;
    if (prepass) {
        colors[0] = {.format = view.format, .writeMask = gpu::Device::ColorMask::None};
        colors[1] = colors[0];
        count = adds ? 2 : 1;
    } else if (render.marks) {
        colors[0].writeMask = gpu::Device::ColorMask::None;
        colors[1].writeMask = gpu::Device::ColorMask::None;
    }

    const bool doubleSided = render.marks || ((bits >> 8U) & 1U) != 0;
    gpu::Device::DepthStencil depthStencil = getDepthState(depthState);
    depthStencil.depthWrite = !render.marks;
    graphics::GpuObject<gpu::Device::Pipeline> made = device.makePipeline({
        .program = program.program.get(),
        .buffers = std::span(inputs.layouts.data(), inputs.bufferCount),
        .attributes = std::span(inputs.attributes.data(), inputs.attributeCount),
        .indexType = mesh.getIndexType(),
        .colors = std::span(colors.data(), count),
        .depthStencil = depthStencil,
        .cullMode = doubleSided ? gpu::Device::CullMode::None : gpu::Device::CullMode::Back,
        .frontFace = getFrontFace(bits),
        .sampleCount = prepass ? view.samples : 1,
        .compileQueue = &device.getPipelineQueue(),
        .label = prepass ? "haylen-prepass3d" : "haylen-gbuffer3d",
    });
    return keepPipeline(shader, key, program, std::move(made));
}

// The pipelines of the casters live with the surface shader, one for each set of caster bits, format and count of samples, and draw depth, into the atlas of the shadows or the depth of a render target, with the half floats of the moments for a caster of a variance filter, or the light that a transparent caster lets through into the transmittance map, which multiplies the colors there and keeps the nearest depth in the alpha, without a depth of its own.
gpu::Device::Pipeline Renderer3D::State::getCasterPipeline(const graphics::Shader& shader, std::uint64_t bits, const Mesh3D& mesh, gpu::Device::PixelFormat format, int samples, std::string_view label) {
    const std::uint64_t key = kCasterKey | bits | (static_cast<std::uint64_t>(samples) << kCasterSamplesShift) | (static_cast<std::uint64_t>(format) << kCasterFormatShift);
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); found.isValid()) {
        return found;
    }

    // A surface shader whose caster variants take no bent positions bends its skinned and morphed casters itself, under the same key.
    auto variantBits = static_cast<std::uint32_t>(bits & ~kMirroredBit);
    const std::vector<std::string_view> declared = shader.getFeatures();
    if (std::ranges::find(declared, kPreskinnedFeature) == declared.end()) {
        variantBits &= ~ShadowPlanner3D::kPreskinnedBit;
    }

    const std::string name = getVariant(shader, getCasterVariant(variantBits), Pass::Caster);
    const graphics::Shader::Program& program = shader.getProgram(device, name, (bits & ShadowPlanner3D::kStereoBit) != 0 ? gpu::Device::kMultiviewViews : 1);
    const VertexInputs inputs = getVertexInputs(shader, name, mesh);
    const bool doubleSided = (bits & ShadowPlanner3D::kDoubleSidedBit) != 0;
    const bool backFaces = (bits & ShadowPlanner3D::kBackFacesBit) != 0;
    const bool moments = (bits & ShadowPlanner3D::kMomentsBit) != 0;
    const bool transmittance = (bits & ShadowPlanner3D::kTransmittanceBit) != 0;
    const bool planar = (bits & ShadowPlanner3D::kPlanarBit) != 0;
    gpu::Device::DepthStencil depthStencil{.format = format, .depthCompare = depth.reversedDepth ? gpu::Device::CompareFunction::Greater : gpu::Device::CompareFunction::Less, .depthWrite = true};
    gpu::Device::ColorTarget color{.format = kMomentsFormat};
    if (transmittance) {
        const gpu::Device::BlendOperation nearest = depth.reversedDepth ? gpu::Device::BlendOperation::Maximum : gpu::Device::BlendOperation::Minimum;
        depthStencil = {};
        color = {.format = kTransmittanceFormat, .blend = {.enabled = true, .sourceColor = gpu::Device::BlendFactor::DestinationColor, .destinationColor = gpu::Device::BlendFactor::Zero, .sourceAlpha = gpu::Device::BlendFactor::One, .destinationAlpha = gpu::Device::BlendFactor::One, .alphaOperation = nearest}};
    }

    // A caster flattened onto a plane marks the stencil of the view wherever it lands, whatever lies in front of it, and a flattened face may turn either way.
    if (planar) {
        const gpu::Device::StencilFace marks{.pass = gpu::Device::StencilOperation::IncrementClamp};
        depthStencil = {.format = format, .depthCompare = gpu::Device::CompareFunction::Always, .stencilEnabled = true, .stencilFront = marks, .stencilBack = marks};
    }

    graphics::GpuObject<gpu::Device::Pipeline> made = device.makePipeline({
        .program = program.program.get(),
        .buffers = std::span(inputs.layouts.data(), inputs.bufferCount),
        .attributes = std::span(inputs.attributes.data(), inputs.attributeCount),
        .indexType = mesh.getIndexType(),
        .colors = moments || transmittance ? std::span(&color, 1) : std::span<const gpu::Device::ColorTarget>{},
        .depthStencil = depthStencil,
        .cullMode = doubleSided || planar ? gpu::Device::CullMode::None : (backFaces ? gpu::Device::CullMode::Front : gpu::Device::CullMode::Back),
        .frontFace = getFrontFace(bits),
        .sampleCount = samples,
        .compileQueue = &device.getPipelineQueue(),
        .label = label,
    });
    return keepPipeline(shader, key, program, std::move(made));
}

void Renderer3D::State::loadSkyShader() {
    if (!skyShader) {
        skyShader = shaders.get("sky3d");
        skyShader->prepareWithout(device, CloudLayers3D::kFeature);
    }
}

// The view shows its background image in the queue of the sky, unless the depth of the background drew it already, and the background of its environment.
bool Renderer3D::State::showsBackground(const View& view) noexcept {
    const bool showsImage = view.camera.clear == Camera3D::Clear::Image && !view.camera.background.depth.isValid();
    return showsImage || view.camera.clear == Camera3D::Clear::Environment;
}

// The fog of the view lies in front of the background that the view clears to, and never over what another view or the 2D renderer drew behind it.
bool Renderer3D::State::fogsBackground(const View& view) noexcept {
    if (view.camera.clear == Camera3D::Clear::None || view.camera.clear == Camera3D::Clear::Depth) {
        return false;
    }

    if (!view.fog || !view.fogVolumes.empty()) {
        return !view.fogVolumes.empty();
    }

    const lighting3d::Fog3D::Options& options = view.fog->getOptions();
    return options.maxOpacity > 0.0F && options.backgroundOpacity > 0.0F;
}

void Renderer3D::State::drawSky(View& view) {
    if (showsBackground(view)) {
        drawBackground(view);
    }

    if (fogsBackground(view)) {
        drawBackgroundFog(view);
    }
}

// The fog in front of the background covers the pixels of the view that no opaque or masked surface covers, along the direction of each pixel of the whole image that the view draws a part of.
void Renderer3D::State::drawBackgroundFog(const View& view) {
    loadSkyShader();
    gpu::Device& gpu = device.getGpu();
    gpu.applyPipeline(getSkyPipeline(view, SkyProgram::Fog));
    gpu::Device::Bindings bindings;
    bindLights(bindings, view, view.lightsBuffer);
    gpu.applyBindings(bindings);

    SkyFogBlock block{.toWorld = {}, .place = getSkyPlace(view)};
    if (view.camera.projection == Camera3D::Projection::Orthographic) {
        // The rays of the view run parallel, so every pixel takes the direction of the view.
        const math::Vec3 forward = view.camera.getForward();
        block.toWorld = {0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, forward.x, forward.y, forward.z, 1.0F};
    } else {
        std::ranges::copy(getSkyToWorld(view).values, block.toWorld.begin());
    }

    gpu.applyUniforms(kOutputBlock, std::as_bytes(std::span(&block, 1)));
    if (view.eyeLayer == 0) {
        const SkyStereoDepthBlock eyes = makeSkyStereoBlock(view);
        gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&eyes, 1)));
        gpu.applyUniforms(kSkyEyesBlock, std::as_bytes(std::span(view.stereoBlock.eye)));
    } else {
        const SkyDepthBlock far{.farDepth = {depth.reversedDepth ? 0.0F : 1.0F, 0.0F, 0.0F, 0.0F}};
        gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&far, 1)));
    }

    gpu.draw(0, 3, 1);
    ++stats.drawCalls;
    ++stats.pipelineChanges;
}

// The background image covers the pixels of the view that no opaque or masked surface covers, at the farthest depth, fitted to the aspect of its projection, and draws over the clear color by its alpha, and each eye of a pass of two views shows its own image. The background of the environment covers them the same way, and a view whose device bakes no environment keeps the clear color there.
void Renderer3D::State::drawBackground(View& view) {
    loadSkyShader();
    if (view.camera.clear == Camera3D::Clear::Environment) {
        if (view.environment) {
            drawEnvironmentBackground(view);
        } else if (view.awaitsSky) {
            ++stats.waitingDraws;
        }
        return;
    }

    if (view.camera.background.projection != Camera3D::BackgroundProjection::Flat) {
        drawPanoramaBackground(view);
        return;
    }

    gpu::Device& gpu = device.getGpu();
    const Camera3D::Background& background = view.camera.background;
    const SkyBlock block = getSkyBlock(view, background.transform * getBackgroundPlace(view, true));
    const SkyDepthBlock far{.farDepth = {depth.reversedDepth ? 0.0F : 1.0F, 0.0F, 0.0F, 0.0F}};

    const bool stereo = view.eyeLayer == 0;
    gpu.applyPipeline(getSkyPipeline(view, SkyProgram::Image));
    gpu::Device::Bindings bindings;
    bindTexture(bindings, 0, background.image);
    if (!stereo) {
        gpu.applyBindings(bindings);
        gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&far, 1)));
        gpu.applyUniforms(kOutputBlock, std::as_bytes(std::span(&block, 1)));
        gpu.draw(0, 3, 1);
        ++stats.drawCalls;
        ++stats.pipelineChanges;
        return;
    }

    const View& second = views[*view.partner];
    const Camera3D::Background& secondBackground = second.camera.background;
    const SkyBlock secondBlock = getSkyBlock(second, secondBackground.transform * getBackgroundPlace(second, true));
    const SkyStereoBlock eyeBlock = joinSkyBlocks(block, secondBlock);
    bindTexture(bindings, 1, secondBackground.image);
    gpu.applyBindings(bindings);
    const SkyStereoDepthBlock eyes = makeSkyStereoBlock(view);
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&eyes, 1)));
    gpu.applyUniforms(kOutputBlock, std::as_bytes(std::span(&eyeBlock, 1)));
    gpu.draw(0, 3, 1);
    ++stats.drawCalls;
    ++stats.pipelineChanges;
}

// The depth of the background turns each distance along the view into the depth of the graphics API through the terms of the projection that hold the distance, which every projection of a camera without an oblique plane keeps apart from the place across the view. The draw comes first and covers every pixel, with the background image of a view that clears to it, so the surfaces that draw after it pass only where they stand nearer than what the image shows. Each eye of a pass of two views shows its own image and depth.
void Renderer3D::State::drawBackgroundDepth(const View& view) {
    loadSkyShader();
    gpu::Device& gpu = device.getGpu();
    const Camera3D::Background& background = view.camera.background;
    const bool showsImage = view.camera.clear == Camera3D::Clear::Image;
    const bool stereo = view.eyeLayer == 0;
    const BackgroundDepthBlock block = getBackgroundDepthBlock(view);

    gpu.applyPipeline(getBackgroundDepthPipeline(view, showsImage));
    gpu::Device::Bindings bindings;
    bindTexture(bindings, 0, background.image);
    bindTexture(bindings, 1, background.depth);
    if (!stereo) {
        const SkyDepthBlock far{.farDepth = {depth.reversedDepth ? 0.0F : 1.0F, 0.0F, 0.0F, 0.0F}};
        gpu.applyBindings(bindings);
        gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&far, 1)));
        gpu.applyUniforms(kOutputBlock, std::as_bytes(std::span(&block, 1)));
        gpu.draw(0, 3, 1);
        ++stats.drawCalls;
        ++stats.pipelineChanges;
        return;
    }

    const View& second = views[*view.partner];
    const BackgroundDepthBlock secondBlock = getBackgroundDepthBlock(second);
    const BackgroundDepthStereoBlock eyeBlock{
        .image = joinSkyBlocks(block.image, secondBlock.image),
        .depthAcross = {block.depthAcross, secondBlock.depthAcross},
        .depthDown = {block.depthDown, secondBlock.depthDown},
        .depthTerms = {block.depthTerms, secondBlock.depthTerms},
        .depthPlace = block.depthPlace,
    };
    bindTexture(bindings, 2, second.camera.background.image);
    bindTexture(bindings, 3, second.camera.background.depth);
    gpu.applyBindings(bindings);
    const SkyStereoDepthBlock eyes = makeSkyStereoBlock(view);
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&eyes, 1)));
    gpu.applyUniforms(kOutputBlock, std::as_bytes(std::span(&eyeBlock, 1)));
    gpu.draw(0, 3, 1);
    ++stats.drawCalls;
    ++stats.pipelineChanges;
}

// The block of the depth of the background of one view: its image, the rows that take a point of the view to the texture coordinates of its depth, the terms of its projection and the place of the depth.
Renderer3D::State::BackgroundDepthBlock Renderer3D::State::getBackgroundDepthBlock(const View& view) const {
    const Camera3D::Background& background = view.camera.background;
    const math::Mat3 depthPlace = background.depthTransform * getBackgroundPlace(view, false);
    const std::array<float, 16>& projection = view.projection.values;
    const float farDepth = depth.reversedDepth ? 0.0F : 1.0F;
    const bool fromMinusOne = depth.depthRange == math::Mat4::DepthRange::NegativeOneToOne;

    BackgroundDepthBlock block{
        .image = getSkyBlock(view, background.transform * getBackgroundPlace(view, true)),
        .depthAcross = {depthPlace.get(0, 0), depthPlace.get(0, 1), depthPlace.get(0, 2), 0.0F},
        .depthDown = {depthPlace.get(1, 0), depthPlace.get(1, 1), depthPlace.get(1, 2), 0.0F},
        .depthTerms = {projection[10], projection[14], projection[11], projection[15]},
        .depthPlace = {farDepth, fromMinusOne ? 1.0F : 0.0F, 0.0F, 0.0F},
    };
    block.image.pixels[2] = view.camera.clear == Camera3D::Clear::Image ? 1.0F : 0.0F;
    return block;
}

// The points of a tile move to their place in the whole image that it draws a part of, fitted to the background image or stretched over the view, and the transforms of the background then take them to where its image and its depth are read.
math::Mat3 Renderer3D::State::getBackgroundPlace(const View& view, bool fitsImage) const {
    const Camera3D::Background& background = view.camera.background;
    const std::array<float, 16>& projection = view.projection.values;
    const float aspect = view.capture != 0 ? static_cast<float>(view.tile.width) / static_cast<float>(view.tile.height) : std::abs(projection[5] / projection[0]);
    const std::array<float, 4> whole = fitsImage ? getBackgroundFit(background, aspect) : std::array<float, 4>{1.0F, 1.0F, 0.0F, 0.0F};
    const float acrossShare = static_cast<float>(view.width) / static_cast<float>(view.tile.width);
    const float downShare = static_cast<float>(view.height) / static_cast<float>(view.tile.height);
    const float left = static_cast<float>(view.tile.x) / static_cast<float>(view.tile.width);
    const float top = static_cast<float>(view.tile.y) / static_cast<float>(view.tile.height);
    return math::Mat3::fromColumns({whole[0] * acrossShare, 0.0F, 0.0F}, {0.0F, whole[1] * downShare, 0.0F}, {whole[0] * left + whole[2], whole[1] * top + whole[3], 1.0F});
}

Renderer3D::State::SkyBlock Renderer3D::State::getSkyBlock(const View& view, const math::Mat3& place) const {
    const Camera3D::Background& background = view.camera.background;
    return {
        .across = {place.get(0, 0), place.get(0, 1), place.get(0, 2), 0.0F},
        .down = {place.get(1, 0), place.get(1, 1), place.get(1, 2), 0.0F},
        .settings = {background.intensity * view.exposure, view.compresses ? 1.0F : 0.0F, background.fit == Camera3D::BackgroundFit::Contain ? 1.0F : 0.0F, background.image.isSampledEncoded() ? 1.0F : 0.0F},
        .pixels = {static_cast<float>(view.width), static_cast<float>(view.height), 0.0F, view.unsignedLight ? 1.0F : 0.0F},
        .stereo = {static_cast<float>(background.layout), static_cast<float>(view.camera.stereoEye), 0.0F, 0.0F},
    };
}

// A panorama of the background looks along the direction of each pixel of the whole image that the view draws a part of, as the background of the environment does, into the equirectangular image through the transform of the background, turned by its rotation, and the eye of each view reads its half of a stereo image.
void Renderer3D::State::drawPanoramaBackground(const View& view) {
    gpu::Device& gpu = device.getGpu();
    const Camera3D::Background& background = view.camera.background;
    const SkyBlock image = getSkyBlock(view, background.transform);
    const bool stereo = view.eyeLayer == 0;
    gpu.applyPipeline(getSkyPipeline(view, SkyProgram::Panorama));
    gpu::Device::Bindings bindings;
    bindTexture(bindings, 0, background.image);
    if (!stereo) {
        SkyPanoramaBlock block{.place = getSkyPlace(view), .image = image, .turn = getPanoramaTurn(background)};
        std::ranges::copy(getSkyToWorld(view).values, block.toWorld.begin());
        const SkyDepthBlock far{.farDepth = {depth.reversedDepth ? 0.0F : 1.0F, 0.0F, 0.0F, 0.0F}};
        gpu.applyBindings(bindings);
        gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&far, 1)));
        gpu.applyUniforms(kOutputBlock, std::as_bytes(std::span(&block, 1)));
        gpu.draw(0, 3, 1);
        ++stats.drawCalls;
        ++stats.pipelineChanges;
        return;
    }

    // Each eye of a pass of two views shows the panorama of its own camera, which the vertex stage looks through the matrix of the eye.
    const View& second = views[*view.partner];
    const Camera3D::Background& secondBackground = second.camera.background;
    const SkyPanoramaStereoBlock eyeBlock{
        .image = joinSkyBlocks(image, getSkyBlock(second, secondBackground.transform)),
        .turn = {getPanoramaTurn(background), getPanoramaTurn(secondBackground)},
    };
    bindTexture(bindings, 1, secondBackground.image);
    gpu.applyBindings(bindings);
    const SkyStereoDepthBlock eyes = makeSkyStereoBlock(view);
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&eyes, 1)));
    gpu.applyUniforms(kOutputBlock, std::as_bytes(std::span(&eyeBlock, 1)));
    gpu.draw(0, 3, 1);
    ++stats.drawCalls;
    ++stats.pipelineChanges;
}

// The block of the background image of both eyes of a pass of two views, from the block of each eye.
Renderer3D::State::SkyStereoBlock Renderer3D::State::joinSkyBlocks(const SkyBlock& first, const SkyBlock& second) noexcept {
    return {.across = {first.across, second.across}, .down = {first.down, second.down}, .settings = {first.settings, second.settings}, .pixels = first.pixels, .stereo = {first.stereo, second.stereo}};
}

// The turn of a panorama around the up axis, its cosine and the negative of its sine, and 1 for a panorama of the half turn in front.
std::array<float, 4> Renderer3D::State::getPanoramaTurn(const Camera3D::Background& background) noexcept {
    const float half = background.projection == Camera3D::BackgroundProjection::Equirect180 ? 1.0F : 0.0F;
    return {std::cos(background.rotation), -std::sin(background.rotation), half, 0.0F};
}

// The inverse of the rotation of a sky as the parts x, y, z and w of a quaternion, which takes a direction of the world back into the cube that holds the sky without its rotation.
std::array<float, 4> Renderer3D::State::getSkyTurn(const math::Quat& rotation) noexcept {
    return {-rotation.x, -rotation.y, -rotation.z, rotation.w};
}

// The scale and offset that take a pixel of the view to its point in the clip space of the whole image that the view draws a part of.
std::array<float, 4> Renderer3D::State::getSkyPlace(const View& view) noexcept {
    const auto tileWidth = static_cast<float>(view.tile.width);
    const auto tileHeight = static_cast<float>(view.tile.height);
    return {2.0F / tileWidth, -2.0F / tileHeight, 2.0F * static_cast<float>(view.tile.x) / tileWidth - 1.0F, 1.0F - 2.0F * static_cast<float>(view.tile.y) / tileHeight};
}

// The place of the eye of a view from the middle of the ground of its background. The picture ends at the dome, so an eye that leaves it sees the picture from the edge.
math::Vec3 Renderer3D::State::getGroundEye(const View& view, const lighting3d::Environment3D::Ground& ground) noexcept {
    const math::DVec3 origin = view.world->getOrigin();
    const math::DVec3 eye = math::DVec3::fromVec3(view.camera.position) + origin - ground.center;
    const double away = eye.getLength();
    const double farthest = static_cast<double>(ground.radius) * kGroundReach;
    return (away > farthest ? eye * (farthest / away) : eye).toVec3();
}

// The background of the environment looks along the direction of each pixel of the whole image that the view draws a part of, through the projection and the turn of the view without its position, into the reflection cube at the level of its blur, turned by the rotation of the sky after its own and lit by its own intensity.
void Renderer3D::State::drawEnvironmentBackground(View& view) {
    view.skyTarget = SkyShader3D::Target{.format = view.format, .depthFormat = view.depthFormat, .reversedDepth = depth.reversedDepth, .samples = view.samples};
    view.skyViews = getViews(view);
    if (showsSkyShader(view) && drawSkyShader(view)) {
        return;
    }

    gpu::Device& gpu = device.getGpu();
    const lighting3d::Environment3D::Options& options = getEnvironment(view)->getOptions();
    const lighting3d::Environment3D::Background& background = options.background;
    const math::Quat rotation = options.sky == lighting3d::Environment3D::Sky::Atmosphere ? math::Quat::identity() : (view.environmentRotation * background.rotation).getNormalized();
    const EnvironmentBaker3D::Bake& bake = *view.environment;
    const math::Mat4 toWorld = getSkyToWorld(view);

    SkyEnvironmentBlock block{
        .place = getSkyPlace(view),
        .settings = {background.intensity * view.exposure * (view.sky ? view.sky->scale * options.intensity : bake.light), view.compresses ? 1.0F : 0.0F, background.blur * static_cast<float>(bake.levels - 1), view.unsignedLight ? 1.0F : 0.0F},
        .turn = getSkyTurn(rotation),
    };
    std::ranges::copy(toWorld.values, block.toWorld.begin());
    const SkyDepthBlock far{.farDepth = {depth.reversedDepth ? 0.0F : 1.0F, 0.0F, 0.0F, 0.0F}};

    const bool holdsBodies = options.sky == lighting3d::Environment3D::Sky::Gradient || options.sky == lighting3d::Environment3D::Sky::Atmosphere;
    const bool stereo = view.eyeLayer == 0;
    const bool cloudy = showsClouds(view);
    gpu.applyPipeline(getSkyPipeline(view, cloudy ? SkyProgram::CloudyBodies : holdsBodies ? SkyProgram::Bodies : background.ground ? SkyProgram::Ground : SkyProgram::Environment));
    gpu::Device::Bindings bindings;
    bindings.textures[0] = bake.cube;
    bindings.samplers[0] = linearSampler;
    if (holdsBodies) {
        bindings.textures[1] = view.sky ? view.sky->table : device.getWhiteTexture().getResource()->getImage();
        bindings.samplers[1] = device.getSampler({.filter = graphics::Texture::Filter::Linear, .wrapU = graphics::Texture::Wrap::Repeat});
    }
    if (cloudy) {
        environments.getClouds().bind(bindings, *view.sky);
    }
    gpu.applyBindings(bindings);
    if (cloudy) {
        const CloudLayers3D::Block layers = CloudLayers3D::makeBlock(options, view.sight, view.sky->scale);
        gpu.applyUniforms(CloudLayers3D::kBlock, std::as_bytes(std::span(&layers, 1)));
    }

    if (stereo) {
        const SkyStereoDepthBlock eyes = makeSkyStereoBlock(view);
        gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&eyes, 1)));
    } else {
        gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&far, 1)));
    }

    if (holdsBodies) {
        const SkyBodiesBlock bodies = makeBodiesBlock(view, block);
        gpu.applyUniforms(kOutputBlock, std::as_bytes(std::span(&bodies, 1)));
    } else if (background.ground) {
        const math::Vec3 first = getGroundEye(view, *background.ground);
        const math::Vec3 second = stereo ? getGroundEye(views[*view.partner], *background.ground) : first;
        const SkyGroundBlock ground{
            .environment = block,
            .ground = {background.ground->radius, background.ground->height, 0.0F, 0.0F},
            .eye = {{{first.x, first.y, first.z, 0.0F}, {second.x, second.y, second.z, 0.0F}}},
        };
        gpu.applyUniforms(kOutputBlock, std::as_bytes(std::span(&ground, 1)));
    } else {
        gpu.applyUniforms(kOutputBlock, std::as_bytes(std::span(&block, 1)));
    }

    gpu.draw(0, 3, 1);
    ++stats.drawCalls;
    ++stats.pipelineChanges;
}

bool Renderer3D::State::awaitsSkyMotion(const View& view, const graphics::Shader& shader) {
    return view.motion.isValid() && skyShaders.getMotionState(shader, view.depthFormat, depth.reversedDepth, view.skyViews) == gpu::Device::PipelineState::Compiling;
}

// The shader runs for each pixel, so its sky stays sharp at any size of the view. A view shows the cube of the sky while its program compiles, and one that never showed a sky waits for it. The first frame of a sky waits for the program of its motion too, since the temporal effects would smear a sky that moves without it, while a view that starts to follow motion under a sky that it shows goes on with that sky.
bool Renderer3D::State::drawSkyShader(View& view) {
    const lighting3d::Environment3D& environment = *getEnvironment(view);
    const lighting3d::Environment3D::Options& options = environment.getOptions();
    const std::array<math::Mat4, gpu::Device::kMultiviewViews> toWorld{getSkyToWorld(view), view.skyViews > 1 ? getSkyToWorld(views[*view.partner]) : math::Mat4::identity()};
    const SkyShader3D::View shown{
        .toWorld = std::span(toWorld).first(static_cast<std::size_t>(view.skyViews)),
        .place = getSkyPlace(view),
        .light = options.background.intensity * view.exposure * options.intensity,
        .compresses = view.compresses,
        .unsignedLight = view.unsignedLight,
    };
    const bool shows = view.shownEnvironment == environment.getId() && !keepsPicture(view);
    const bool awaitsMotion = awaitsSkyMotion(view, options.shader) && !shows;
    const gpu::Device::PipelineState progress = skyShaders.getState(options.shader, *view.skyTarget, view.skyViews);
    if (progress == gpu::Device::PipelineState::Compiling || awaitsMotion) {
        view.settling = true;
        if (!view.shownEnvironment || keepsPicture(view)) {
            ++stats.waitingDraws;
        }
        return false;
    }

    // The second eye of a pass of two views draws no background of its own, so it takes what the pass showed.
    view.shownEnvironment = environment.getId();
    if (view.skyViews > 1) {
        View& second = views[*view.partner];
        second.shownEnvironment = view.shownEnvironment;
        second.skyTarget = view.skyTarget;
        second.skyViews = view.skyViews;
    }

    if (progress != gpu::Device::PipelineState::Ready) {
        return false;
    }

    skyShaders.draw(options.shader, options.values, getSkyMoment(view), shown, *view.skyTarget);
    ++stats.drawCalls;
    ++stats.pipelineChanges;
    return true;
}

// The sun and the moon stay where the lights of the world come from while the background alone turns.
SkyShader3D::Moment Renderer3D::State::getSkyMoment(const View& view) {
    const math::Quat turn = getEnvironment(view)->getOptions().background.rotation.getNormalized();
    SkyBodies3D bodies = view.sight.bodies;
    bodies.turn(turn.getInverse());
    return {.time = view.skyTime, .lights = view.feedsWorld, .bodies = bodies, .rotation = (view.environmentRotation * turn).getNormalized()};
}

// The disk of a body gives a surface that faces it the light of the body, so it holds that light over the angle that it covers. A view that the world reads shows no body, since the surfaces take that light from the lights already. The air dims the disk as it stands at its middle, its bottom and its top, since a low one reddens toward the horizon. A blurred background spreads the disks as the roughness of its level spreads a reflection, and shows them through the mean of its clouds.
Renderer3D::State::SkyBodiesBlock Renderer3D::State::makeBodiesBlock(const View& view, const SkyEnvironmentBlock& environment) const {
    const lighting3d::Environment3D::Options& options = getEnvironment(view)->getOptions();
    const bool holdsAir = options.sky == lighting3d::Environment3D::Sky::Atmosphere;
    const AirOptics3D optics(options.atmosphere);
    const double height = view.sight.height;
    const double horizon = holdsAir ? optics.getHorizon(height) : 0.0;
    SkyBodiesBlock block{.environment = environment, .sky = {view.sky ? 1.0F : 0.0F, static_cast<float>(horizon), static_cast<float>(AirTables3D::kSkyRows), holdsAir ? 0.0F : 1.0F}};
    if (view.feedsWorld) {
        return block;
    }

    const float light = options.intensity * options.background.intensity * view.exposure;
    const float blur = options.background.blur;
    const float shown = blur > 0.0F ? light * CloudLayers3D::getMeanLight(options) : light;
    std::size_t place = 0;
    for (const SkyBodies3D::Body& body : {view.sight.bodies.sun, view.sight.bodies.moon}) {
        const float covered = body.edge > 0.0F ? math::Math::kPi * body.edge * body.edge : 1.0F;
        math::Vec3 through{1.0F, 1.0F, 1.0F};
        if (holdsAir) {
            // clang-format off
            const auto fade = [&](float up) {
                const math::Vec3 share = optics.getThrough(height, static_cast<double>(body.toward.y) + static_cast<double>(up * body.edge));
                return math::Vec3{std::log(std::max(share.x, kDarkestShare)), std::log(std::max(share.y, kDarkestShare)), std::log(std::max(share.z, kDarkestShare))};
            };
            // clang-format on
            const math::Vec3 middle = fade(0.0F);
            const math::Vec3 top = fade(1.0F);
            const math::Vec3 bottom = fade(-1.0F);
            const math::Vec3 slope = (top - bottom) * 0.5F;
            const math::Vec3 bend = (top + bottom) * 0.5F - middle;
            block.slope[place] = {slope.x, slope.y, slope.z, 0.0F};
            block.bend[place] = {bend.x, bend.y, bend.z, 0.0F};
            through = {std::exp(middle.x), std::exp(middle.y), std::exp(middle.z)};
        }

        const math::Vec3 disk = (blur > 0.0F ? body.getShine() : body.light) * through * (shown / covered);
        block.toward[place] = {body.toward.x, body.toward.y, body.toward.z, body.edge};
        block.disk[place] = {disk.x, disk.y, disk.z, blur * blur * kBlurredDisk};
        ++place;
    }

    // A sharp moon in its phase shades its disk by the direction of the sun, and stars show in a sharp sky alone.
    const SkyBodies3D::Body& sun = view.sight.bodies.sun;
    const bool phased = holdsAir && options.atmosphere.moonPhases && sun.shines() && blur == 0.0F;
    block.sunward = {sun.toward.x, sun.toward.y, sun.toward.z, phased ? 1.0F : 0.0F};
    if (!holdsAir || blur > 0.0F) {
        return block;
    }

    const math::Vec3 overhead = optics.getThrough(height, 1.0);
    block.starTurn = getSkyTurn(getStarRotation(view));
    block.starAir = {-std::log(std::max(overhead.x, kDarkestShare)), -std::log(std::max(overhead.y, kDarkestShare)), -std::log(std::max(overhead.z, kDarkestShare)), options.starIntensity * light * optics.getDarkness(view.sight)};
    return block;
}

// The camera names the environment of the view, or else its world does, and the view takes the bake of that environment, turned by the rotation of its sky and then, for the environment of the world, by the environment rotation of the world. A device that bakes no environments draws the view without one, which the log says once.
void Renderer3D::State::findEnvironment(View& view) {
    const bool named = getEnvironment(view).has_value();
    if (!named && view.camera.clear == Camera3D::Clear::Environment) {
        throw std::invalid_argument("A 3D camera that clears to the environment needs an environment, of its own or of the world it draws. Give the camera or the world an environment, or clear to a color.");
    }

    takeSky(view);
    const bool lacks = named && !view.picks && !EnvironmentBaker3D::canBake(device.getGpu().getCapabilities());
    degradations.add(Degradation3D::Kind::Environment, lacks ? 1 : 0, deviceSupport.getReason(Degradation3D::Kind::Environment), core::Log::Level::Info);
}

// A view asks for its sky as the app draws it, so the frame knows that its light still bakes, and once more as the frame ends, when its world holds the lights that the view draws. A view whose new sky is one of a shader goes on with the environment that it showed until that shader compiled and its light is there.
void Renderer3D::State::takeSky(View& view) {
    if (view.skyFrame + 1 < frame || view.skyWorld.lock() != view.world) {
        view.shownEnvironment.reset();
        view.skyTarget.reset();
    }

    view.skyFrame = frame;
    view.skyWorld = view.world;
    view.heldEnvironment.reset();
    view.awaitsSky = false;
    view.sharpSky = false;
    takeEnvironment(view);

    const std::optional<lighting3d::Environment3D>& own = getOwnEnvironment(view);
    if (view.picks || !own || !EnvironmentBaker3D::canBake(device.getGpu().getCapabilities())) {
        return;
    }

    const lighting3d::Environment3D::Options& options = own->getOptions();
    const bool shows = showsSkyShader(view);
    if (shows && view.skyTarget) {
        const gpu::Device::PipelineState progress = skyShaders.getState(options.shader, *view.skyTarget, view.skyViews);
        view.sharpSky = progress == gpu::Device::PipelineState::Ready;
        view.awaitsSky = awaitsSkyMotion(view, options.shader) || progress == gpu::Device::PipelineState::Compiling;
    }

    const bool lit = view.environment && (view.environment->ambient || options.sky != lighting3d::Environment3D::Sky::Shader);
    view.awaitsSky = view.awaitsSky || !lit || view.environment->pending;
    view.settling = view.settling || view.awaitsSky;
    if (!view.awaitsSky && !shows) {
        view.shownEnvironment = own->getId();
    }

    const bool replaces = view.shownEnvironment && *view.shownEnvironment != own->getId();
    if (!view.awaitsSky || !replaces || keepsPicture(view)) {
        return;
    }

    if (const lighting3d::Environment3D* shown = environments.findReady(*view.shownEnvironment)) {
        environments.excuse(*own, view.sight, frame);
        view.heldEnvironment = *shown;
        takeEnvironment(view);
    }
}

bool Renderer3D::State::showsSkyShader(const View& view) noexcept {
    const std::optional<lighting3d::Environment3D>& environment = getEnvironment(view);
    if (!view.environment || view.camera.clear != Camera3D::Clear::Environment) {
        return false;
    }

    const lighting3d::Environment3D::Options& options = environment->getOptions();
    return options.sky == lighting3d::Environment3D::Sky::Shader && options.background.blur == 0.0F && !options.background.ground;
}

bool Renderer3D::State::keepsPicture(const View& view) noexcept {
    return view.capture != 0 || view.prepares || view.probeFace || view.cells;
}

bool Renderer3D::State::holdsSkyTime(const View& view) const noexcept {
    const bool captured = view.capture != 0 && !captures.empty() && captures.front().number == view.capture;
    return captured || (view.traces && view.tracer && view.tracer->shows());
}

double Renderer3D::State::findSkyTime(const View& view, double now) {
    if (!holdsSkyTime(view)) {
        return now;
    }

    if (view.capture == 0) {
        return view.skyTime;
    }

    CaptureJob& job = captures.front();
    if (!job.skyTime) {
        job.skyTime = now;
    }
    return *job.skyTime;
}

void Renderer3D::State::takeEnvironment(View& view) {
    view.sky.reset();
    view.cloudShadows = {};
    view.dimsLights = false;
    const std::optional<lighting3d::Environment3D>& environment = getEnvironment(view);
    if (view.picks || !environment) {
        view.environment.reset();
        return;
    }

    const lighting3d::Environment3D::Options& options = environment->getOptions();
    const bool holdsAir = options.sky == lighting3d::Environment3D::Sky::Atmosphere;
    view.sight = SkySight3D::find(*view.world, options, getSkyEye(view), getWorldTurn(view));
    environments.getClouds().place(view.sight, *environment, frame);
    view.environment = environments.request(*environment, view.sight, frame);
    view.ambientIntensity = options.ambientIntensity;
    if (!holdsAir) {
        view.environmentRotation = (getWorldTurn(view) * options.rotation).getNormalized();
        return;
    }

    view.environmentRotation = math::Quat::identity();
    view.arriving = findArriving(options, view.sight);
    if (CloudLayers3D::isVisible(options)) {
        shadeLights(view);
    }

    if (isDimming(options, view.sight)) {
        dimLights(view);
    }

    if (view.environment && view.camera.clear == Camera3D::Clear::Environment && options.background.blur == 0.0F) {
        view.sky = environments.requestSky(options.atmosphere, view.sight, frame);
    }
}

// A light throws one picture, so one with a cookie or over the caustics of a water takes the clouds evenly.
void Renderer3D::State::shadeLights(View& view) {
    const std::array<const SkyBodies3D::Body*, 2> bodies{&view.sight.bodies.sun, &view.sight.bodies.moon};
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        if (!bodies[index]->shines()) {
            continue;
        }

        const lighting3d::Light3D& light = view.world->getLights()[bodies[index]->place];
        const bool throwsPicture = light.cookie.isValid() || findCaustics(*view.world, light) != nullptr;
        view.cloudShadows[index] = environments.getClouds().findShadow(*getEnvironment(view), view.sight, *bodies[index], throwsPicture);
        view.arriving[index] = view.arriving[index] * view.cloudShadows[index].light;
    }
}

bool Renderer3D::State::showsClouds(const View& view) noexcept {
    return view.sky && CloudLayers3D::isVisible(getEnvironment(view)->getOptions());
}

std::array<math::Vec3, 2> Renderer3D::State::findArriving(const lighting3d::Environment3D::Options& options, const SkySight3D& sight) {
    if (!options.atmosphere.dimsLights) {
        return {math::Vec3{1.0F, 1.0F, 1.0F}, math::Vec3{1.0F, 1.0F, 1.0F}};
    }

    const AirOptics3D optics(options.atmosphere);
    return {optics.getArriving(sight.height, sight.bodies.sun), optics.getArriving(sight.height, sight.bodies.moon) * optics.getMoonShare(sight)};
}

bool Renderer3D::State::isDimming(const lighting3d::Environment3D::Options& options, const SkySight3D& sight) noexcept {
    return options.sky == lighting3d::Environment3D::Sky::Atmosphere && (options.atmosphere.dimsLights || CloudLayers3D::isVisible(options) || sight.bodies.moon.phase < 1.0F);
}

// The copy of the lights keeps its memory, and takes the lights of the world again only when one of them changed.
void Renderer3D::State::dimLights(View& view) {
    const RenderWorld3D& world = *view.world;
    const std::span<const lighting3d::Light3D> lights = world.getLights();
    if (view.dimmedWorld.lock() != view.world || view.dimmedVersion != world.getLightsVersion() || view.dimmedLights.size() != lights.size()) {
        view.dimmedLights.assign(lights.begin(), lights.end());
        view.dimmedWorld = view.world;
        view.dimmedVersion = world.getLightsVersion();
    }

    view.dimsLights = dimBodies(view.sight, view.arriving, view.dimmedLights);
}

// The light of a body turns into a color with its largest channel at 1 and the intensity that goes with it, and a body whose light does not arrive neither lights nor casts shadows.
bool Renderer3D::State::dimBodies(const SkySight3D& sight, const std::array<math::Vec3, 2>& arriving, std::span<lighting3d::Light3D> lights) {
    const std::array<const SkyBodies3D::Body*, 2> bodies{&sight.bodies.sun, &sight.bodies.moon};
    bool dims = false;
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        const SkyBodies3D::Body& body = *bodies[index];
        if (!body.shines()) {
            continue;
        }

        const math::Vec3 light = body.getShine() * arriving[index];
        const float strongest = std::max({light.x, light.y, light.z});
        lighting3d::Light3D& dimmed = lights[body.place];
        dimmed.visible = strongest > 0.0F;
        dimmed.intensity = strongest;
        dimmed.temperature = lighting3d::Light3D::kWhiteTemperature;
        if (dimmed.visible) {
            const math::Vec3 color = light / strongest;
            dimmed.color = math::Color::fromLinear({color.x, color.y, color.z, 1.0F});
        }

        dims = true;
    }

    return dims;
}

// The paths meet the environment of the world alone, since a lightmap serves every camera, and its lights take the mean of the clouds, which move on after the bake.
void Renderer3D::State::takeBakeSky() {
    bakeSky.reset();
    bakeSkyWaits = false;
    const LightmapBakes3D::Subject subject = lightmapBakes.getSubject();
    if (!subject.world || !shadersRead) {
        return;
    }

    const RenderWorld3D& world = *subject.world;
    bakeLights.assign(world.getLights().begin(), world.getLights().end());
    const std::optional<lighting3d::Environment3D>& environment = world.getEnvironment();
    if (!environment) {
        return;
    }

    const lighting3d::Environment3D::Options& options = environment->getOptions();
    SkySight3D sight = SkySight3D::find(world, options, subject.place);
    if (isDimming(options, sight)) {
        CloudLayers3D& clouds = environments.getClouds();
        clouds.place(sight, *environment, frame);
        std::array<math::Vec3, 2> arriving = findArriving(options, sight);
        const std::array<const SkyBodies3D::Body*, 2> bodies{&sight.bodies.sun, &sight.bodies.moon};
        for (std::size_t index = 0; index < bodies.size(); ++index) {
            arriving[index] = arriving[index] * clouds.findShadow(*environment, sight, *bodies[index], true).light;
        }

        static_cast<void>(dimBodies(sight, arriving, bakeLights));
    }

    const std::optional<EnvironmentBaker3D::Bake> bake = environments.request(*environment, sight, frame);
    if (!bake) {
        lightmapBakes.fail(std::string(deviceSupport.getReason(Degradation3D::Kind::Environment)));
        return;
    }

    const bool holdsAir = options.sky == lighting3d::Environment3D::Sky::Atmosphere;
    const math::Quat turn = holdsAir ? math::Quat::identity() : (world.getEnvironmentRotation() * options.rotation).getNormalized();
    bakeSky = LightmapBakes3D::Sky{.cube = bake->cube, .turn = getSkyTurn(turn), .light = options.ambientIntensity * bake->light, .revision = bake->revision};
    bakeSkyWaits = !bake->complete && !bake->follows;
}

// The sky that the paths read draws first, whether a view of the frame asked for it or not.
void Renderer3D::State::updateLightmapBake() {
    if (!lightmapBakes.isBaking() || !shadersRead) {
        return;
    }

    if (!traceMeshes) {
        traceMeshes.emplace(device, jobs);
    }

    lightmapBakes.update({.number = frame, .lights = bakeLights, .sky = bakeSky, .skyWaits = bakeSkyWaits, .gpuTime = gpuTime, .interval = frameInterval}, *traceMeshes);
    // clang-format off
    composer.getRenderGraph().addStep("haylen-lightmap-bake3d", [this](const graphics::RenderGraph&) {
        lightLayers.render();
        environments.bake(frame);
        if (lightmapBakes.isTracing()) {
            lightmapBakes.trace();
        }
    });
    // clang-format on
}

math::Vec3 Renderer3D::State::getSkyEye(const View& view) noexcept {
    return view.cells ? math::Vec3{} : view.camera.position;
}

const std::optional<lighting3d::Environment3D>& Renderer3D::State::getEnvironment(const View& view) noexcept {
    return view.heldEnvironment ? view.heldEnvironment : getOwnEnvironment(view);
}

math::Quat Renderer3D::State::getWorldTurn(const View& view) noexcept {
    return view.camera.environment ? math::Quat::identity() : view.world->getEnvironmentRotation();
}

const std::optional<lighting3d::Environment3D>& Renderer3D::State::getOwnEnvironment(const View& view) noexcept {
    return view.camera.environment ? view.camera.environment : view.world->getEnvironment();
}

std::span<const lighting3d::Light3D> Renderer3D::State::getLights(const View& view) noexcept {
    return view.dimsLights ? std::span<const lighting3d::Light3D>(view.dimmedLights) : view.world->getLights();
}

// The scale and offset of the texture coordinates of the image across the view: the image fills the view when stretched, fills its longer side and loses the edges of the other when it covers, and fills its shorter side with bars along the other when the view contains it.
std::array<float, 4> Renderer3D::State::getBackgroundFit(const Camera3D::Background& background, float viewAspect) noexcept {
    if (background.fit == Camera3D::BackgroundFit::Stretch) {
        return {1.0F, 1.0F, 0.0F, 0.0F};
    }

    // The image of one eye of a stereo layout takes half of the image.
    const float across = background.layout == ImageLayout3D::SideBySide ? 0.5F : 1.0F;
    const float down = background.layout == ImageLayout3D::TopAndBottom ? 0.5F : 1.0F;
    const float imageAspect = static_cast<float>(background.image.getWidth()) * across / (static_cast<float>(background.image.getHeight()) * down);
    const bool wider = viewAspect > imageAspect;
    const bool fillsWidth = background.fit == Camera3D::BackgroundFit::Cover ? wider : !wider;
    if (fillsWidth) {
        const float scale = imageAspect / viewAspect;
        return {1.0F, scale, 0.0F, (1.0F - scale) * 0.5F};
    }

    const float scale = viewAspect / imageAspect;
    return {scale, 1.0F, (1.0F - scale) * 0.5F, 0.0F};
}

// The matrix from the corners of the view to the near plane in the world, through the projection and the turn of the view without its position, so the camera of the matrix stands at the origin.
math::Mat4 Renderer3D::State::getSkyToWorld(const View& view) const {
    const float nearDepth = depth.reversedDepth ? 1.0F : depth.depthRange == math::Mat4::DepthRange::ZeroToOne ? 0.0F : -1.0F;
    math::Mat4 nearPlane = math::Mat4::identity();
    nearPlane.values[10] = nearDepth;
    return (view.projection * getTurn(view.viewMatrix)).getInverse() * nearPlane;
}

math::Mat4 Renderer3D::State::getTurn(const math::Mat4& viewMatrix) noexcept {
    math::Mat4 turn = viewMatrix;
    turn.values[12] = 0.0F;
    turn.values[13] = 0.0F;
    turn.values[14] = 0.0F;
    return turn;
}

// The sky of an atmosphere stands still in its world while its stars turn, and the stars are what shows where the sky moved to.
std::optional<math::Quat> Renderer3D::State::getSkyRotation(const View& view) {
    const Camera3D::Background& background = view.camera.background;
    if (view.camera.clear == Camera3D::Clear::Image && background.projection != Camera3D::BackgroundProjection::Flat) {
        return math::Quat::fromAxisAngle(math::Vec3::up(), background.rotation);
    }

    if (view.camera.clear != Camera3D::Clear::Environment || !view.environment) {
        return std::nullopt;
    }

    const lighting3d::Environment3D::Options& options = getEnvironment(view)->getOptions();
    const bool holdsAir = options.sky == lighting3d::Environment3D::Sky::Atmosphere;
    return holdsAir ? getStarRotation(view) : (view.environmentRotation * options.background.rotation).getNormalized();
}

// The stars of an atmosphere turn with the rotation of its environment, and with that of the world where the world names it.
math::Quat Renderer3D::State::getStarRotation(const View& view) {
    return (getWorldTurn(view) * getEnvironment(view)->getOptions().rotation).getNormalized();
}

// The ground that the picture behind a view lies on, or nothing for a sky that is far away on every side.
const lighting3d::Environment3D::Ground* Renderer3D::State::findSkyGround(const View& view) {
    if (view.camera.clear != Camera3D::Clear::Environment || !view.environment) {
        return nullptr;
    }

    const std::optional<lighting3d::Environment3D::Ground>& ground = getEnvironment(view)->getOptions().background.ground;
    return ground ? &*ground : nullptr;
}

// The clear values of the G-buffer already say that a sky without motion stayed, so a view whose camera and sky hold still draws nothing here.
void Renderer3D::State::drawSkyMotion(View& view) {
    if (!getSkyRotation(view)) {
        return;
    }

    const bool stereo = view.eyeLayer == 0;
    const SkyMotion first = findSkyMotion(view);
    const SkyMotion second = stereo ? findSkyMotion(views[*view.partner]) : first;
    const bool shaded = showsSkyShader(view) && SkyShader3D::declaresMotion(getEnvironment(view)->getOptions().shader, getViews(view));
    const bool flowed = shaded && view.continues && view.previousSkyTime != view.skyTime;
    if (!first.moved && !second.moved && !flowed) {
        return;
    }

    if (shaded && drawSkyShaderMotion(view, first, second)) {
        ++stats.drawCalls;
        ++stats.pipelineChanges;
        return;
    }

    gpu::Device& gpu = device.getGpu();
    const lighting3d::Environment3D::Ground* ground = findSkyGround(view);
    const bool cloudy = showsClouds(view);
    gpu.applyPipeline(getSkyMotionPipeline(view, cloudy ? SkyMotionProgram::Clouds : ground != nullptr ? SkyMotionProgram::Ground : SkyMotionProgram::Far));
    const std::array<float, 4> pixels{static_cast<float>(view.width), static_cast<float>(view.height), depth.reversedDepth ? 0.0F : 1.0F, 0.0F};
    if (ground != nullptr) {
        applyGroundMotion(view, pixels, *ground, first, second);
    } else if (cloudy) {
        applyCloudsMotion(view, pixels, first, second);
    } else if (stereo) {
        const SkyMotionStereoBlock block{.pixels = pixels, .toPrevious = {(first.toPrevious * getSkyToWorld(view)).values, (second.toPrevious * getSkyToWorld(views[*view.partner])).values}};
        gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&block, 1)));
    } else {
        const SkyMotionBlock block{.pixels = pixels, .toPrevious = (first.toPrevious * getSkyToWorld(view)).values};
        gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&block, 1)));
    }

    gpu.draw(0, 3, 1);
    ++stats.drawCalls;
    ++stats.pipelineChanges;
}

bool Renderer3D::State::drawSkyShaderMotion(const View& view, const SkyMotion& first, const SkyMotion& second) {
    const lighting3d::Environment3D::Options& options = getEnvironment(view)->getOptions();
    const auto count = static_cast<std::size_t>(getViews(view));
    const std::array<math::Mat4, gpu::Device::kMultiviewViews> toWorld{getSkyToWorld(view), count > 1 ? getSkyToWorld(views[*view.partner]) : math::Mat4::identity()};
    const std::array<math::Mat4, gpu::Device::kMultiviewViews> toPrevious{first.toPrevious, second.toPrevious};
    const SkyShader3D::Motion motion{
        .toWorld = std::span(toWorld).first(count),
        .toPrevious = std::span(toPrevious).first(count),
        .place = getSkyPlace(view),
        .pixels = {static_cast<float>(view.width), static_cast<float>(view.height)},
        .timeBefore = view.continues ? view.previousSkyTime : view.skyTime,
    };
    return skyShaders.drawMotion(options.shader, options.values, getSkyMoment(view), motion, view.depthFormat, depth.reversedDepth);
}

void Renderer3D::State::applyCloudsMotion(const View& view, const std::array<float, 4>& pixels, const SkyMotion& first, const SkyMotion& second) {
    gpu::Device& gpu = device.getGpu();
    const math::Mat4 toWorld = getSkyToWorld(view);
    if (view.eyeLayer != 0) {
        const SkyCloudsMotionBlock block{.pixels = pixels, .toPrevious = (first.toPrevious * toWorld).values, .cloudsToPrevious = (first.cloudsToPrevious * toWorld).values, .cloudsSide = getCloudsSide(toWorld, first.side)};
        gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&block, 1)));
        return;
    }

    const math::Mat4 otherToWorld = getSkyToWorld(views[*view.partner]);
    const SkyCloudsMotionStereoBlock block{
        .pixels = pixels,
        .toPrevious = {(first.toPrevious * toWorld).values, (second.toPrevious * otherToWorld).values},
        .cloudsToPrevious = {(first.cloudsToPrevious * toWorld).values, (second.cloudsToPrevious * otherToWorld).values},
        .cloudsSide = {getCloudsSide(toWorld, first.side), getCloudsSide(otherToWorld, second.side)},
    };
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&block, 1)));
}

// The row of the matrix that gives the height of a direction of the world, which grows toward the side of the clouds.
std::array<float, 4> Renderer3D::State::getCloudsSide(const math::Mat4& toWorld, float side) noexcept {
    return {toWorld.values[1] * side, toWorld.values[5] * side, toWorld.values[9] * side, toWorld.values[13] * side};
}

void Renderer3D::State::applyGroundMotion(const View& view, const std::array<float, 4>& pixels, const lighting3d::Environment3D::Ground& ground, const SkyMotion& first, const SkyMotion& second) {
    gpu::Device& gpu = device.getGpu();
    const std::array<float, 4> dome{ground.radius, ground.height, 0.0F, 0.0F};
    const std::array<float, 4> eye{view.groundEye.x, view.groundEye.y, view.groundEye.z, 0.0F};
    if (view.eyeLayer != 0) {
        const SkyGroundMotionBlock block{.pixels = pixels, .ground = dome, .toWorld = getSkyToWorld(view).values, .toPrevious = first.toPrevious.values, .eye = eye};
        gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&block, 1)));
        return;
    }

    const View& other = views[*view.partner];
    const SkyGroundMotionStereoBlock block{
        .pixels = pixels,
        .ground = dome,
        .toWorld = {getSkyToWorld(view).values, getSkyToWorld(other).values},
        .toPrevious = {first.toPrevious.values, second.toPrevious.values},
        .eye = {{eye, {other.groundEye.x, other.groundEye.y, other.groundEye.z, 0.0F}}},
    };
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&block, 1)));
}

// The way back turns a direction of the world to where the sky stood in the frame before and looks at it through the camera of that frame, with the jitter of this one, as the surfaces do. A sky on a ground hands over the point of its picture that the ray meets, which the eye of the frame before saw from its own place.
Renderer3D::State::SkyMotion Renderer3D::State::findSkyMotion(View& view) const {
    const math::Quat rotation = getSkyRotation(view).value_or(math::Quat::identity());
    const lighting3d::Environment3D::Ground* ground = findSkyGround(view);
    const math::Vec3 eye = ground != nullptr ? getGroundEye(view, *ground) : math::Vec3{};
    const math::Quat rotationBefore = std::exchange(view.skyRotation, rotation);
    const math::Vec3 eyeBefore = std::exchange(view.groundEye, eye);
    const bool turned = view.continues && rotationBefore != rotation;
    const bool walked = view.continues && eyeBefore != eye;
    const bool looked = view.steadyProjection != view.previousSteadyProjection || getTurn(view.viewMatrix) != getTurn(view.previousViewMatrix);

    const math::Quat back = turned ? (rotationBefore * rotation.getInverse()).getNormalized() : math::Quat::identity();
    const math::Vec3 seenFrom = ground != nullptr ? math::Vec3{0.0F, ground->height, 0.0F} - (walked ? eyeBefore : eye) : math::Vec3{};
    const math::Mat4 before = applyJitter(view.previousSteadyProjection, view.jitter, view.width, view.height) * getTurn(view.previousViewMatrix);
    const math::Mat4 toPrevious = before * math::Mat4::compose(seenFrom, back, {1.0F, 1.0F, 1.0F});
    if (!showsClouds(view)) {
        view.skyClouds.reset();
        return {.toPrevious = toPrevious, .cloudsToPrevious = toPrevious, .moved = turned || walked || looked};
    }

    const CloudLayers3D::Places cloudsBefore = view.continues ? view.skyClouds.value_or(view.sight.clouds) : view.sight.clouds;
    view.skyClouds = view.sight.clouds;
    const CloudLayers3D::WayBack clouds = CloudLayers3D::getWayBack(getEnvironment(view)->getOptions(), view.sight.clouds, cloudsBefore);
    const bool drifted = clouds.turn != math::Mat4::identity();
    return {.toPrevious = toPrevious, .cloudsToPrevious = before * clouds.turn, .side = clouds.side, .moved = turned || looked || drifted};
}

gpu::Device::Pipeline Renderer3D::State::getSkyMotionPipeline(const View& view, SkyMotionProgram program) {
    const graphics::Shader& shader = shaders.get("skymotion3d");
    const bool stereo = view.eyeLayer == 0;
    const std::uint64_t key = static_cast<std::uint64_t>(view.depthFormat) | (stereo ? std::uint64_t{1} << 8U : 0U) | (static_cast<std::uint64_t>(program) << 9U);
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); found.isValid()) {
        return found;
    }

    const std::array<gpu::Device::ColorTarget, 2> colors{{{.format = ViewEffect3D::kNormalsFormat}, {.format = ViewEffect3D::kMotionFormat}}};
    const gpu::Device::DepthStencil depthStencil{.format = view.depthFormat, .depthCompare = depth.reversedDepth ? gpu::Device::CompareFunction::GreaterEqual : gpu::Device::CompareFunction::LessEqual, .depthWrite = false};
    const std::string_view name = kSkyMotionPrograms[static_cast<std::size_t>(program) * 2 + (stereo ? 1 : 0)];
    const graphics::Shader::Program& made = shader.getProgram(device, name, stereo ? gpu::Device::kMultiviewViews : 1);
    return shader.keepPipeline(key, device.makePipeline({.program = made.program.get(), .colors = std::span(colors), .depthStencil = depthStencil, .label = "haylen-skymotion3d"}));
}

// The sky of a pass of two views takes the matrix of each eye in its vertex stage, the first eye from its view and the second from the view of the other eye.
Renderer3D::State::SkyStereoDepthBlock Renderer3D::State::makeSkyStereoBlock(const View& view) const {
    SkyStereoDepthBlock block{.farDepth = {depth.reversedDepth ? 0.0F : 1.0F, 0.0F, 0.0F, 0.0F}};
    block.eyeToWorld[0] = getSkyToWorld(view).values;
    block.eyeToWorld[1] = getSkyToWorld(views[*view.partner]).values;
    return block;
}

// The pipelines of the background image, of the panorama of the background and of the background of the environment live with the sky program, one for each program, count of samples, format, whether the view holds a stencil and count of views, and pass only at the farthest depth, which they do not write.
gpu::Device::Pipeline Renderer3D::State::getSkyPipeline(const View& view, SkyProgram program) {
    const bool stereo = view.eyeLayer == 0;
    const std::uint64_t key = static_cast<std::uint64_t>(view.samples) | (static_cast<std::uint64_t>(view.format) << 8U) | (view.stencilDepth ? std::uint64_t{1} << 16U : 0U) | (stereo ? std::uint64_t{1} << 17U : 0U) | (static_cast<std::uint64_t>(program) << 20U);
    if (const gpu::Device::Pipeline found = skyShader->findPipeline(key); found.isValid()) {
        return found;
    }

    using Factor = gpu::Device::BlendFactor;
    gpu::Device::ColorTarget color{.format = view.format};
    color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha};
    const gpu::Device::DepthStencil depthStencil{.format = view.depthFormat, .depthCompare = depth.reversedDepth ? gpu::Device::CompareFunction::GreaterEqual : gpu::Device::CompareFunction::LessEqual, .depthWrite = false};
    const std::string_view name = kSkyPrograms[static_cast<std::size_t>(program) * 2 + (stereo ? 1 : 0)];
    const graphics::Shader::Program& skyProgram = skyShader->getProgram(device, name, stereo ? gpu::Device::kMultiviewViews : 1);
    graphics::GpuObject<gpu::Device::Pipeline> pipeline = device.makePipeline({.program = skyProgram.program.get(), .colors = std::span(&color, 1), .depthStencil = depthStencil, .sampleCount = view.samples, .label = "haylen-sky3d"});
    return skyShader->keepPipeline(key, std::move(pipeline));
}

// The pipelines of the depth of the background write the depths that stand nearer than the depth of the view, every one after a clear, and the color of the background image only where the view clears to it, one for each count of samples, format, whether the view holds a stencil, whether it shows the image and count of views. A device that loses the depth of a draw without color writes keeps the color of the view through a blend that takes none of the draw.
gpu::Device::Pipeline Renderer3D::State::getBackgroundDepthPipeline(const View& view, bool showsImage) {
    const bool stereo = view.eyeLayer == 0;
    const std::uint64_t key = static_cast<std::uint64_t>(view.samples) | (static_cast<std::uint64_t>(view.format) << 8U) | (view.stencilDepth ? std::uint64_t{1} << 16U : 0U) | (std::uint64_t{1} << 19U) | (showsImage ? std::uint64_t{1} << 18U : 0U) | (stereo ? std::uint64_t{1} << 17U : 0U);
    if (const gpu::Device::Pipeline found = skyShader->findPipeline(key); found.isValid()) {
        return found;
    }

    using Factor = gpu::Device::BlendFactor;
    gpu::Device::ColorTarget color{.format = view.format};
    if (showsImage) {
        color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha};
    } else if (device.getGpu().getCapabilities().colorlessFragmentDepth) {
        color.writeMask = gpu::Device::ColorMask::None;
    } else {
        color.blend = {.enabled = true, .sourceColor = Factor::Zero, .destinationColor = Factor::One, .sourceAlpha = Factor::Zero, .destinationAlpha = Factor::One};
    }

    const gpu::Device::DepthStencil depthStencil{.format = view.depthFormat, .depthCompare = depth.reversedDepth ? gpu::Device::CompareFunction::GreaterEqual : gpu::Device::CompareFunction::LessEqual, .depthWrite = true};
    const graphics::Shader::Program& program = skyShader->getProgram(device, stereo ? "sky3d_depth_stereo" : "sky3d_depth", stereo ? gpu::Device::kMultiviewViews : 1);
    graphics::GpuObject<gpu::Device::Pipeline> made = device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .depthStencil = depthStencil, .sampleCount = view.samples, .label = "haylen-sky3d-depth"});
    return skyShader->keepPipeline(key, std::move(made));
}

// The samples of the view resolve into its image of one sample through a pass that weighs each sample by 1 / (1 + luma), which equals the average of the samples tone mapped by x / (1 + luma) and mapped back by x / (1 - luma), so a very bright sample on an edge does not wash the dark samples of its pixel out, while a pixel of one light keeps it.
// A view takes the slot of the next view of the frame with what it draws through and where it lands, inside the scissor of its camera, and returns its slot.
std::size_t Renderer3D::State::addView(const std::shared_ptr<RenderWorld3D>& world, const Sight& sight, const math::Rect2D& destination, int samples, gpu::Device::PixelFormat format) {
    loadShaders();
    if (viewCount == views.size()) {
        views.emplace_back();
    }

    View& view = views[viewCount];
    const Camera3D& given = *sight.camera;
    const DebugView3D shown = findDebugView(sight);
    const bool sameCamera = view.givenCamera == given && view.debugView == shown;
    view.debugView = shown;
    if (shown != DebugView3D::None && !sameCamera) {
        takeDebugCamera(view.debugCamera, given);
    }

    const Camera3D& camera = shown == DebugView3D::None ? given : view.debugCamera;
    const bool onScreen = sight.capture == 0 && !sight.cells && composer.getCurrentDestination() == 0;
    choosePaths(view, sight);
    const bool dynamic = sight.capture == 0 && !camera.renderHeight && !view.traces && camera.dynamicResolution.value_or(onScreen);
    const float scale = findScale(camera, sight.height) * (dynamic ? adaptation.resolutionScale : 1.0F);
    const int width = scaleSide(sight.width, scale);
    const int height = scaleSide(sight.height, scale);

    // A slot that drew the frame before over the same area with the same cuts of its camera keeps what it drew through, for the motion and its antialiasing, and one that drew it at the same size too keeps the history of its effects.
    view.continues = view.drawnFrame + 1 == frame && view.areaWidth == sight.width && view.areaHeight == sight.height && view.cuts == camera.cuts && view.capture == sight.capture;
    view.history = view.continues && view.width == width && view.height == height;
    if (view.continues) {
        view.previousViewMatrix = view.viewMatrix;
        view.previousProjection = view.projection;
        view.previousSteadyProjection = view.steadyProjection;
        view.previousViewProjection = view.viewProjection;
        view.previousReconstruction = makeReconstruction(view);
        view.previousJitter = view.jitter;
    }

    // The matrices and the camera of the frame before look at the same places of the world from the origin that it has now.
    const math::DVec3 moved = world->getOrigin() - view.origin;
    view.origin = world->getOrigin();
    if (view.continues && moved != math::DVec3{}) {
        const math::Mat4 back = math::Mat4::fromLinear(math::Mat3::identity(), moved.toVec3());
        view.previousViewMatrix = view.previousViewMatrix * back;
        view.previousViewProjection = view.previousViewProjection * back;
        view.givenCamera.shiftOrigin(moved);
        parameters.forgetDrawn();
    }

    // The renderer counts its frames from 1, so a slot that never drew holds the frame 0 and starts its own count at 0.
    view.slotFrame = view.drawnFrame == 0 ? 0 : view.slotFrame + 1;
    view.cuts = camera.cuts;
    view.capture = sight.capture;
    view.settling = false;
    view.number = sight.number;
    view.cells = sight.cells;
    view.onScreen = onScreen;
    view.peak = view.onScreen ? screenHeadroom : 1.0F;
    view.wideGamut = view.onScreen && screenColorSpace == graphics::Texture::ColorSpace::DisplayP3 && camera.outputColorSpace == graphics::Texture::ColorSpace::Srgb;
    const std::array<float, 16>& rows = sight.viewMatrix.values;
    view.showsShadows = false;
    view.debug->begin({rows[0], rows[4], rows[8]}, {rows[1], rows[5], rows[9]}, world);
    view.tileFrame = sight.tileFrame;
    view.lockedExposure = sight.lockedExposure;
    view.measuresWhole = sight.measuresWhole;
    view.prepares = sight.prepares;
    view.picks = sight.picks;
    view.feedsWorld = sight.feedsWorld;
    view.without = sight.without;
    view.probeFace = sight.probeFace;
    view.impostor = sight.impostor;
    view.seesLiveProbes = false;
    view.grouped = sight.group != nullptr;
    view.leader = sight.leader.value_or(viewCount);
    view.partner.reset();
    view.eyeLayer = -1;
    if (sight.group != nullptr) {
        view.group = *sight.group;
        view.groupProjection = sight.groupProjection;
    }

    const std::size_t into = composer.getCurrentDestination();
    const bool writesTargetDepth = into != 0 && !sight.cells && keepsDepth(composer.getCaptureTarget(into));
    view.depthTarget = writesTargetDepth ? composer.getCaptureTarget(into) : graphics::RenderTarget{};
    view.tile = sight.capture != 0 ? scaleTile(sight.tile, scale) : ViewTile3D{.width = width, .height = height};
    view.areaTile = sight.capture != 0 ? sight.tile : ViewTile3D{.width = sight.width, .height = sight.height};

    view.cameraKept = view.history && sameCamera;
    view.givenCamera = given;
    view.drawnFrame = frame;
    view.waiting = false;
    view.coarse = false;
    view.measuredRates = false;
    view.world = world;
    view.camera = camera;
    view.camera.position = sight.position;
    view.camera.stereoEye = sight.eye.value_or(camera.stereoEye);
    findEnvironment(view);
    view.seesAir = !sight.picks && shown == DebugView3D::None;
    view.fog = !view.seesAir ? std::nullopt : camera.fog ? camera.fog : world->getFog();
    view.area = sight.area;
    view.scissor = camera.scissor ? placePart(*camera.scissor, destination).intersection(sight.area) : sight.area;
    view.channels = sight.channels;
    view.lines = sight.lines;
    view.parity = sight.parity;
    view.width = width;
    view.height = height;
    view.areaWidth = sight.width;
    view.areaHeight = sight.height;
    view.scale = scale;
    view.samples = samples;
    view.format = format;
    view.compresses = format == gpu::Device::PixelFormat::Rgba8Srgb;
    view.unsignedLight = format != gpu::Device::PixelFormat::Rgba16Float;
    // An antialiasing that gathers samples over frames moves the projection by its jitter of the frame, and the steady projection without it tells when the view holds still. A view whose antialiasing shows the image it kept draws without jitter, so the effects that read its depth after the antialiasing stay as still as that image.
    findAntialiasing(view, camera);
    const bool smaller = width <= sight.width && height <= sight.height && (width < sight.width || height < sight.height);
    view.upscales = view.antialiasingNeeds.upscales && camera.upscaling == Camera3D::Upscaling::Temporal && smaller;
    const int lightWidth = view.upscales ? sight.width : width;
    const int lightHeight = view.upscales ? sight.height : height;
    view.lightHolds = view.continues && view.lightWidth == lightWidth && view.lightHeight == lightHeight;
    view.lightWidth = lightWidth;
    view.lightHeight = lightHeight;
    const float enlarged = std::max(static_cast<float>(lightWidth) / static_cast<float>(width), static_cast<float>(lightHeight) / static_cast<float>(height));
    const bool showedPaths = std::exchange(view.traced, nullptr) != nullptr;
    const bool jitters = view.antialiasingNeeds.jitter && !(view.history && view.cameraKept && (view.resolved || showedPaths));
    view.jittered = jitters;
    view.jitter = jitters ? view.antialiasing->getJitter(getEffectFrame(view), enlarged) : math::Vec2{};
    static_assert(std::has_single_bit(ViewEffect3D::kNoiseFrames) && kAlphaNoiseStride % 2 == 1);
    const std::uint64_t alphaStep = getEffectFrame(view) % ViewEffect3D::kNoiseFrames * kAlphaNoiseStride % ViewEffect3D::kNoiseFrames;
    view.alphaNoise = jitters ? (static_cast<float>(alphaStep) + 0.5F) / static_cast<float>(ViewEffect3D::kNoiseFrames) : -1.0F;
    view.steadyProjection = sight.projection;
    view.viewMatrix = sight.viewMatrix;
    view.projection = view.antialiasingNeeds.jitter ? applyJitter(sight.projection, view.jitter, width, height) : sight.projection;
    view.viewProjection = view.projection * sight.viewMatrix;
    view.inverseViewProjection = view.viewProjection.getInverse();
    view.planningViewProjection = sight.wholeProjection ? *sight.wholeProjection * sight.viewMatrix : view.viewProjection;
    view.planningProjection = sight.wholeProjection.value_or(sight.projection);
    if (sight.group != nullptr) {
        view.planningViewProjection = sight.groupProjection * sight.group->getViewMatrix();
        view.planningProjection = sight.groupProjection;
    }

    // An orthographic projection spreads its depth evenly along the distance already, so its views keep the depth of clip space.
    view.logarithmicDepth = camera.logarithmicDepth && camera.projection != Camera3D::Projection::Orthographic;
    view.prepassed = camera.depthPrepass && (!view.logarithmicDepth || device.getGpu().getCapabilities().colorlessFragmentDepth);
    if (camera.depthPrepass && !view.prepassed && !prepassNoted) {
        prepassNoted = true;
        core::Log::info("This device loses the depth that a draw without color writes from its fragment stage, which logarithmic depth writes, so 3D views with logarithmic depth draw without their depth prepass here, with the same image.");
    }
    if (!view.continues) {
        view.previousViewMatrix = view.viewMatrix;
        view.previousProjection = view.projection;
        view.previousSteadyProjection = view.steadyProjection;
        view.previousViewProjection = view.viewProjection;
        view.previousJitter = view.jitter;
    }

    placeDepth(view);
    if (!view.continues) {
        view.previousReconstruction = makeReconstruction(view);
    }
    view.exposure = shown == DebugView3D::None ? camera.getAppliedExposure() : 1.0F;
    Camera3D::checkWhitePoint(camera.post.whitePoint);
    camera.post.grading.check();
    view.adapts = view.lockedExposure.isValid() || canAdapt(camera);

    // The view of the whole image of a capture takes its exposure at once, from images of its own.
    if (view.measuresWhole) {
        view.adapted = {};
    }
    findEffects(view);
    const RenderWorld3D::View shownView{.world = world, .camera = view.camera, .destination = view.onScreen ? composer.getViewport().getVisibleRect() : destination, .pixels = {static_cast<float>(width), static_cast<float>(height)}, .viewer = sight.viewer.value_or(camera.position), .screenOrder = view.onScreen ? sight.order : std::nullopt, .hidden = sight.feedsWorld || sight.prepares};
    findPostEffects(view, shownView);
    const bool measures = sight.capture == 0 && !sight.probeFace && !sight.impostor && anchors.plan({.camera = given, .viewProjection = view.steadyProjection * view.viewMatrix, .worldChanged = world->hasChanged(), .frame = frame});
    view.anchorCamera = measures ? &given : nullptr;
    view.sceneDepth.reset();
    view.weighs = camera.transparency == Camera3D::Transparency::Weighted && deviceSupport.weighsTransparency(samples);
    view.tone = toneMappings.find(camera.post.toneMapping)->second;
    if (sight.picks) {
        return viewCount++;
    }

    const bool fewer = !camera.samples && samples < DeviceSupport3D::kDefaultSamples && !gathersSamples(camera);
    degradations.add(Degradation3D::Kind::ColorFormat, view.compresses && !camera.colorFormat ? 1 : 0, deviceSupport.getReason(Degradation3D::Kind::ColorFormat), core::Log::Level::Info);
    degradations.add(Degradation3D::Kind::Samples, fewer ? 1 : 0, deviceSupport.getReason(Degradation3D::Kind::Samples), core::Log::Level::Info);
    degradations.add(Degradation3D::Kind::AutoExposure, camera.autoExposure && !view.adapts ? 1 : 0, deviceSupport.getReason(Degradation3D::Kind::AutoExposure));
    ++stats.views;
    world->seeParts(shownView);
    return viewCount++;
}

// The size of a view against its area: the resolution scale of its camera, or the one that draws the height that the camera fixes.
float Renderer3D::State::findScale(const Camera3D& camera, int height) noexcept {
    return camera.renderHeight ? static_cast<float>(*camera.renderHeight) / static_cast<float>(height) : camera.resolutionScale;
}

// A side of a view in pixels at a resolution scale, at least one pixel.
int Renderer3D::State::scaleSide(int side, float scale) noexcept {
    return std::max(1, static_cast<int>(std::lround(static_cast<float>(side) * scale)));
}

// A view covers the viewport of its camera in the destination, in whole pixels that the resolution scale may not take past the largest image of the device, and a view whose viewport and scissor lie wholly outside the destination shows nothing, so it draws nothing. Each edge of the viewport rounds to the nearest pixel, so the image of the view lands on the pixels it covers without a resample, and views that share an edge meet without a gap or an overlap on every graphics API.
std::optional<Renderer3D::State::Placement> Renderer3D::State::placeView(const Camera3D& camera, const math::Rect2D& destination) {
    const math::Rect2D part = camera.getViewArea(destination);
    const float left = std::round(part.x);
    const float top = std::round(part.y);
    const math::Rect2D area{left, top, std::max(1.0F, std::round(part.getRight()) - left), std::max(1.0F, std::round(part.getBottom()) - top)};
    if (camera.scissor) {
        Camera3D::checkPart(*camera.scissor);
    }

    const auto [format, samples] = checkCamera(camera);
    const math::Vec2 size{area.width, area.height};
    camera.checkScale();
    const int largest = device.getGpu().getCapabilities().maxImageSize;
    const float scale = findScale(camera, static_cast<int>(size.y));
    const int scaledWidth = scaleSide(static_cast<int>(size.x), scale);
    const int scaledHeight = scaleSide(static_cast<int>(size.y), scale);
    if (scaledWidth > largest || scaledHeight > largest) {
        throw std::invalid_argument(std::format("A 3D view of {} by {} pixels at the resolution scale {} draws {} by {} pixels, more than this device holds in an image, {} pixels on a side. Lower the {} of the camera.", size.x, size.y, scale, scaledWidth, scaledHeight, largest, camera.renderHeight ? "render height" : "resolution scale"));
    }

    const math::Rect2D shown = camera.scissor ? placePart(*camera.scissor, destination).intersection(area) : area;
    if (shown.intersection(destination).isEmpty()) {
        return std::nullopt;
    }

    // A debug view draws one sample in each pixel, so the edges of its surfaces mix no values.
    const bool shows = debugView != DebugView3D::None || camera.debugView != DebugView3D::None;
    return Placement{.area = area, .size = size, .format = format, .samples = shows ? 1 : samples};
}

std::uint32_t Renderer3D::State::getWithout(const ViewOptions& options) noexcept {
    return options.without ? options.without->getId() : 0;
}

// An eye of a stereo camera sees through the camera moved to the eye, which ranks its lights and plans its shadows from there, with the projection of the eye for the whole area, so an eye that covers half the area squeezes the view into its half as a display of stereo halves takes it.
Renderer3D::State::Sight Renderer3D::State::seeEye(const Camera3D& camera, Camera3D::Eye eye, const math::Rect2D& area, math::Vec2 size, const DepthConvention3D& depth) {
    return {.camera = &camera, .position = camera.getEyePosition(eye), .width = static_cast<int>(size.x), .height = static_cast<int>(size.y), .viewMatrix = camera.getEyeViewMatrix(eye), .projection = camera.getEyeProjectionMatrix(eye, size, depth.depthRange, depth.reversedDepth), .area = area, .eye = eye};
}

// A view adapts its exposure where the device draws into images of one channel of half floats, and keeps the exposure of its camera elsewhere.
bool Renderer3D::State::canAdapt(const Camera3D& camera) const {
    if (!camera.autoExposure) {
        return false;
    }

    camera.autoExposure->check();
    return device.getGpu().getCapabilities().getFormat(gpu::Device::PixelFormat::R16Float).render;
}

// The light of the view goes into the logarithms of its luminance, which shrink to their average in one texel, and the exposure of the frame before moves toward the one that takes that average to middle gray, by the speeds of the camera over the time of the frame.
void Renderer3D::State::adaptExposure(View& view) {
    const Camera3D::AutoExposure& settings = *view.camera.autoExposure;
    const bool fresh = !view.adapted[0].isValid();
    if (fresh) {
        for (std::size_t index = 0; index < kLuminanceSides.size(); ++index) {
            view.luminance[index] = device.createRenderTarget(kLuminanceSides[index], kLuminanceSides[index], {.filter = graphics::Texture::Filter::Nearest}, {.colors = {gpu::Device::PixelFormat::R16Float}, .announcesLoss = false});
        }

        for (graphics::RenderTarget& image : view.adapted) {
            image = device.createRenderTarget(1, 1, {.filter = graphics::Texture::Filter::Nearest}, {.colors = {gpu::Device::PixelFormat::R16Float}, .announcesLoss = false});
        }
    }

    const gpu::Device::Sampler nearest = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu::Device::Bindings measure;
    measure.textures[0] = view.light;
    measure.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Linear});
    const float lookup = 1.0F / static_cast<float>(4 * kLuminanceSides[0]);
    const LuminanceBlock luminance{.settings = {lookup, lookup, view.compresses ? 1.0F : 0.0F, 0.0F}};
    drawExposurePass(view.luminance[0], "exposure3d_luminance", getViews(view) > 1, measure, std::as_bytes(std::span(&luminance, 1)));

    for (std::size_t index = 1; index < kLuminanceSides.size(); ++index) {
        gpu::Device::Bindings reduce;
        reduce.textures[0] = view.luminance[index - 1].getTexture().getResource()->getImage();
        reduce.samplers[0] = nearest;
        drawExposurePass(view.luminance[index], "exposure3d_reduce", false, reduce, {});
    }

    const std::size_t next = view.adaptedIndex ^ 1U;
    gpu::Device::Bindings adapt;
    adapt.textures[0] = view.luminance.back().getTexture().getResource()->getImage();
    adapt.textures[1] = view.adapted[view.adaptedIndex].getTexture().getResource()->getImage();
    adapt.samplers[0] = nearest;
    const float middleGray = std::log2(0.18F);
    const AdaptBlock block{.settings = {settings.speedUp * frameSeconds, settings.speedDown * frameSeconds, settings.minStops, settings.maxStops}, .target = {middleGray + settings.compensation, fresh ? 1.0F : 0.0F, 0.0F, 0.0F}};
    drawExposurePass(view.adapted[next], "exposure3d_adapt", false, adapt, std::as_bytes(std::span(&block, 1)));
    view.adaptedIndex = next;
}

void Renderer3D::State::drawExposurePass(const graphics::RenderTarget& target, std::string_view program, bool layers, const gpu::Device::Bindings& bindings, std::span<const std::byte> block) {
    gpu::Device& gpu = device.getGpu();
    const gpu::Device::ColorAttachment color{.image = target.getTexture().getResource()->getImage(), .load = gpu::Device::Load::DontCare};
    composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-exposure3d-pass"});
    ++stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(target.getWidth()), static_cast<float>(target.getHeight())};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    gpu.applyPipeline(getExposurePipeline(program, layers));
    gpu.applyBindings(bindings);

    const TurnBlock turn{.turn = {kIdentity[0], kIdentity[1], kIdentity[4], kIdentity[5]}};
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    if (!block.empty()) {
        gpu.applyUniforms(kOutputBlock, block);
    }

    gpu.draw(0, 3, 1);
    ++stats.drawCalls;
    composer.endPass();
}

// The three programs of the exposure keep one pipeline each, which draws into one channel of half floats, and the measure of a view of two eyes one more, whose variant `layer` measures the light of both eyes, so both take one exposure.
gpu::Device::Pipeline Renderer3D::State::getExposurePipeline(std::string_view program, bool layers) {
    const std::uint64_t key = (program == "exposure3d_luminance" ? 0U : program == "exposure3d_reduce" ? 1U : 2U) | (layers ? 4U : 0U);
    if (const gpu::Device::Pipeline found = exposureShader->findPipeline(key); found.isValid()) {
        return found;
    }

    constexpr std::array<std::string_view, 1> kLayer{"layer"};
    const std::string name = exposureShader->findVariant(program, layers ? std::span<const std::string_view>(kLayer) : std::span<const std::string_view>()).value();
    const gpu::Device::ColorTarget color{.format = gpu::Device::PixelFormat::R16Float};
    const graphics::Shader::Program& made = exposureShader->getProgram(device, name);
    graphics::GpuObject<gpu::Device::Pipeline> pipeline = device.makePipeline({.program = made.program.get(), .colors = std::span(&color, 1), .label = "haylen-exposure3d"});
    return exposureShader->keepPipeline(key, std::move(pipeline));
}

void Renderer3D::State::resolveView(const View& view, std::size_t index) {
    gpu::Device& gpu = device.getGpu();
    const gpu::Device::ColorAttachment color{.image = view.target.getTexture(index).getResource()->getImage(), .load = gpu::Device::Load::DontCare};
    composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-resolve3d-pass"});
    ++stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    gpu.applyPipeline(getResolvePipeline(view.format));

    gpu::Device::Bindings bindings;
    bindings.textures[0] = view.target.getColorAttachment(index);
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu.applyBindings(bindings);

    const TurnBlock turn{.turn = {kIdentity[0], kIdentity[1], kIdentity[4], kIdentity[5]}};
    const ResolveBlock settings{.settings = {static_cast<float>(view.samples), 0.0F, 0.0F, 0.0F}};
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.applyUniforms(kOutputBlock, std::as_bytes(std::span(&settings, 1)));
    gpu.draw(0, 3, 1);
    ++stats.drawCalls;
    composer.endPass();
}

// The light that the blended surfaces of a view add lies in the second color of its image, or of the images of both eyes in a pass of two views, and a view whose effects alone add light starts it as an image that a pass clears.
gpu::Device::Image Renderer3D::State::getAdded(const View& view) {
    if (view.blendsAdded) {
        return view.eyeLayer == 0 ? view.stereoAdded.get() : view.target.getTexture(1).getResource()->getImage();
    }

    if (!view.keepsAdded) {
        return {};
    }

    const gpu::Device::ColorAttachment cleared{.image = view.cleared.light[0].get(), .load = gpu::Device::Load::Clear, .clear = math::Color::transparent()};
    composer.beginPass({.colors = std::span(&cleared, 1), .label = "haylen-added3d-pass", .views = getViews(view)});
    ++stats.passes;
    composer.endPass();
    return view.cleared.light[0].get();
}

gpu::Device::Pipeline Renderer3D::State::getResolvePipeline(gpu::Device::PixelFormat format) {
    const auto key = static_cast<std::uint64_t>(format);
    if (const gpu::Device::Pipeline found = resolveShader->findPipeline(key); found.isValid()) {
        return found;
    }

    const gpu::Device::ColorTarget color{.format = format};
    const graphics::Shader::Program& program = resolveShader->getProgram(device, "resolve3d");
    graphics::GpuObject<gpu::Device::Pipeline> made = device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .label = "haylen-resolve3d"});
    return resolveShader->keepPipeline(key, std::move(made));
}

// A camera whose grading changes nothing keeps its colors out of the grading of the output, and the base look of AgX out of its look.
Renderer3D::State::OutputBlock Renderer3D::State::makeOutputBlock(const View& view) {
    const Camera3D& camera = view.camera;
    const Camera3D::Grading& grading = camera.post.grading;
    const bool graded = !grading.isNeutral();
    const AgxLookValues& look = kAgxLooks[static_cast<std::size_t>(camera.post.agxLook)];

    OutputBlock block{.settings = {static_cast<float>(view.lines), static_cast<float>(view.parity), graded ? 1.0F : 0.0F, 0.0F}, .area = {view.area.x, view.area.y, view.area.width, view.area.height}};
    block.gradeBlue[3] = camera.post.whitePoint;
    block.lookSlope = {look.slope.x, look.slope.y, look.slope.z, look.saturation};
    block.lookPower = {look.power.x, look.power.y, look.power.z, camera.post.agxLook == Camera3D::AgxLook::Base ? 0.0F : 1.0F};
    block.lut[3] = view.compresses ? 1.0F : 0.0F;
    const OutputSpace space = getOutputSpace(view.wideGamut ? graphics::Texture::ColorSpace::DisplayP3 : camera.outputColorSpace);
    for (std::size_t row = 0; row < 3; ++row) {
        const math::Vec3 to = space.toOutput.getRow(row);
        const math::Vec3 from = space.fromOutput.getRow(row);
        block.toOutput[row] = {to.x, to.y, to.z, 0.0F};
        block.fromOutput[row] = {from.x, from.y, from.z, 0.0F};
    }

    const bool encodes = camera.outputColorSpace != graphics::Texture::ColorSpace::Linear;
    const float encoding = view.wideGamut ? 2.0F : 1.0F;
    block.outputSpace = {space.luminance.x, space.luminance.y, space.luminance.z, encodes ? encoding : 0.0F};
    block.toneSettings = {camera.post.toneSettings.x, camera.post.toneSettings.y, camera.post.toneSettings.z, camera.post.toneSettings.w};
    block.display = {view.peak, view.wideGamut ? 1.0F : 0.0F, static_cast<float>(std::max(view.eyeLayer, 0)), 0.0F};
    if (!graded) {
        return block;
    }

    const math::Mat3 light = grading.getLightMatrix();
    const math::Vec3 red = light.getRow(0);
    const math::Vec3 green = light.getRow(1);
    const math::Vec3 blue = light.getRow(2);
    block.gradeRed = {red.x, red.y, red.z, grading.contrast};
    block.gradeGreen = {green.x, green.y, green.z, grading.brightness};
    block.gradeBlue = {blue.x, blue.y, blue.z, camera.post.whitePoint};
    block.lift = {grading.lift.x, grading.lift.y, grading.lift.z, 0.0F};
    block.inverseGamma = {1.0F / grading.gamma.x, 1.0F / grading.gamma.y, 1.0F / grading.gamma.z, 0.0F};
    block.gain = {grading.gain.x, grading.gain.y, grading.gain.z, 0.0F};
    if (grading.lut.isValid()) {
        const auto steps = static_cast<float>(grading.lut.getWidth());
        block.lut = {(steps - 1.0F) / steps, 0.5F / steps, grading.lutStrength, block.lut[3]};
    }

    return block;
}

// The output of a view of sRGB or of linear light keeps the primaries of sRGB, and one of Display P3 moves to its primaries. The columns of each matrix are the primaries of one space seen in the other.
Renderer3D::State::OutputSpace Renderer3D::State::getOutputSpace(graphics::Texture::ColorSpace space) noexcept {
    if (space != graphics::Texture::ColorSpace::DisplayP3) {
        return {.toOutput = math::Mat3::identity(), .fromOutput = math::Mat3::identity(), .luminance = {0.2126F, 0.7152F, 0.0722F}};
    }

    using Kind = math::ColorSpace::Kind;
    const std::array<math::Color, 3> primaries{math::Color{1.0F, 0.0F, 0.0F, 1.0F}, math::Color{0.0F, 1.0F, 0.0F, 1.0F}, math::Color{0.0F, 0.0F, 1.0F, 1.0F}};
    std::array<math::Vec3, 3> to{};
    std::array<math::Vec3, 3> from{};
    for (std::size_t axis = 0; axis < 3; ++axis) {
        const math::Color moved = math::ColorSpace::convert(primaries[axis], Kind::Srgb, Kind::DisplayP3);
        const math::Color back = math::ColorSpace::convert(primaries[axis], Kind::DisplayP3, Kind::Srgb);
        to[axis] = {moved.r, moved.g, moved.b};
        from[axis] = {back.r, back.g, back.b};
    }

    const math::Vec3 luminance{math::ColorSpace::luminance(primaries[0], Kind::DisplayP3), math::ColorSpace::luminance(primaries[1], Kind::DisplayP3), math::ColorSpace::luminance(primaries[2], Kind::DisplayP3)};
    return {.toOutput = math::Mat3::fromColumns(to[0], to[1], to[2]), .fromOutput = math::Mat3::fromColumns(from[0], from[1], from[2]), .luminance = luminance};
}

// The colors of a view reach a swapchain without its alpha unless the pass keeps it, and blend over what lies there unless the view clears to its own colors.
gpu::Device::ColorTarget Renderer3D::State::makeDestinationTarget(const graphics::FramePass& pass, bool over, gpu::Device::ColorMask channels) noexcept {
    using Factor = gpu::Device::BlendFactor;
    const bool swapchain = pass.kind == graphics::FramePass::Kind::Swapchain;
    const gpu::Device::ColorMask written = swapchain && !pass.transparent ? gpu::Device::ColorMask::Rgb : gpu::Device::ColorMask::All;
    const auto mask = static_cast<gpu::Device::ColorMask>(static_cast<std::uint8_t>(written) & static_cast<std::uint8_t>(channels));
    gpu::Device::ColorTarget color{.format = pass.color, .writeMask = mask};
    if (over) {
        color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha};
    }

    return color;
}

// The pipelines of the output live with the shader of each tone mapping, one for each variant, kind of destination, format, sample count, blend and the channels that a view writes. The swapchain of an opaque window keeps an alpha of 1.
gpu::Device::Pipeline Renderer3D::State::getOutputPipeline(const graphics::FramePass& pass, bool over, const graphics::Shader& tone, unsigned variant, gpu::Device::ColorMask channels) {
    return getOutputPipeline(makeDestinationTarget(pass, over, channels), pass.samples, pass.kind == graphics::FramePass::Kind::Swapchain, tone, variant);
}

gpu::Device::Pipeline Renderer3D::State::getOutputPipeline(const gpu::Device::ColorTarget& color, int samples, bool swapchain, const graphics::Shader& tone, unsigned variant) {
    const std::uint64_t key = (swapchain ? 1U : 0U) | (color.blend.enabled ? 4U : 0U) | (static_cast<std::uint64_t>(color.format) << 8U) | (static_cast<std::uint64_t>(samples) << 16U) | (static_cast<std::uint64_t>(color.writeMask) << 32U) | (static_cast<std::uint64_t>(variant) << 40U);
    if (const gpu::Device::Pipeline found = tone.findPipeline(key); found.isValid()) {
        return found;
    }

    std::array<std::string_view, kOutputFeatures.size()> storage{};
    const std::optional<std::string> name = tone.findVariant(tone.getSourcePrograms().front(), getOutputFeatures(variant, storage));
    const graphics::Shader::Program& program = tone.getProgram(device, name.value());
    graphics::GpuObject<gpu::Device::Pipeline> made = device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .sampleCount = samples, .swapchain = swapchain, .label = "haylen-output3d"});
    return tone.keepPipeline(key, std::move(made));
}

// The features of a variant of a tone mapping, which its bits pick from `kOutputFeatures` in their order.
std::span<const std::string_view> Renderer3D::State::getOutputFeatures(unsigned variant, std::array<std::string_view, kOutputFeatures.size()>& features) noexcept {
    std::size_t count = 0;
    for (std::size_t index = 0; index < kOutputFeatures.size(); ++index) {
        if ((variant & (1U << index)) != 0) {
            features[count++] = kOutputFeatures[index];
        }
    }

    return std::span<const std::string_view>(features.data(), count);
}

// The variant of the tone mapping of a view: the bits of its color table, its automatic exposure, the added light that it keeps, the layer of the light of a pair of eyes that it shows and the light of its surfaces without tone mapping, in the order of `kOutputFeatures`.
unsigned Renderer3D::State::getOutputVariant(const View& view) noexcept {
    return (view.camera.post.grading.lut.isValid() ? 1U : 0U) | (view.adapts ? 2U : 0U) | (view.additive.isValid() ? 4U : 0U) | (view.eyeLayer >= 0 ? kLayerOutput : 0U) | (view.untoned.isValid() ? kUntonedOutput : 0U);
}

// The copy into a destination keeps its pipelines in the present shader past those of the encoding, which `ScreenPass3D` keys by their format, channels and views alone, and the copy of an eye of a pair that draws both eyes in one pass reads the layer of the eye through the variant `layer`.
gpu::Device::Pipeline Renderer3D::State::getPresentPipeline(const graphics::FramePass& pass, bool over, bool adds, bool layer, gpu::Device::ColorMask channels) {
    const gpu::Device::ColorTarget color = makeDestinationTarget(pass, over, channels);
    const bool swapchain = pass.kind == graphics::FramePass::Kind::Swapchain;
    const std::uint64_t key = (1ULL << 48U) | (adds ? 1ULL << 40U : 0U) | (layer ? 1ULL << 41U : 0U) | (swapchain ? 1U : 0U) | (over ? 4U : 0U) | (static_cast<std::uint64_t>(color.format) << 8U) | (static_cast<std::uint64_t>(pass.samples) << 16U) | (static_cast<std::uint64_t>(color.writeMask) << 32U);
    if (const gpu::Device::Pipeline found = presentShader->findPipeline(key); found.isValid()) {
        return found;
    }

    std::array<std::string_view, 2> features{};
    std::size_t count = 0;
    if (adds) {
        features[count++] = "additive";
    }

    if (layer) {
        features[count++] = "layer";
    }

    const std::string name = presentShader->findVariant("present3d", std::span<const std::string_view>(features.data(), count)).value();
    const graphics::Shader::Program& program = presentShader->getProgram(device, name);
    graphics::GpuObject<gpu::Device::Pipeline> made = device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .sampleCount = pass.samples, .swapchain = swapchain, .label = "haylen-present3d"});
    return presentShader->keepPipeline(key, std::move(made));
}

// The tone mappings of the engine take their names now and their packages the first time a view draws.
Renderer3D::Renderer3D() = default;

Renderer3D::~Renderer3D() {
    stop();
}

void Renderer3D::start(graphics::Device& device, core::JobSystem& jobs, graphics::FrameComposer& composer, const Shaders3D& shaders, const RenderSettings3D& settings) {
    if (state) {
        throw std::logic_error("The 3D renderer already runs.");
    }

    if (settings.lights < 1 || settings.lights > RenderSettings3D::kMaxLights) {
        throw std::invalid_argument(std::format("The light budget of the 3D renderer must be a whole number from 1 to {}, not {}.", RenderSettings3D::kMaxLights, settings.lights));
    }

    if (!RenderSettings3D::isDecalTextureSize(settings.decalTextureSize)) {
        throw std::invalid_argument(std::format("The size of the decal textures of the 3D renderer must be a power of 2 from {} to {}, not {}.", RenderSettings3D::kMinDecalTextureSize, RenderSettings3D::kMaxDecalTextureSize, settings.decalTextureSize));
    }

    settings.quality.check(shaders.getFeatures(), settings.lights);

    state = std::make_unique<State>(device, jobs, composer, shaders, settings);

    static_cast<void>(addEffect("ambientOcclusion", std::make_shared<AmbientOcclusion3D>(device)));
    static_cast<void>(addEffect("contactShadows", std::make_shared<ContactShadows3D>(device)));
    static_cast<void>(addEffect("screenReflections", std::make_shared<ScreenReflections3D>(device)));
    static_cast<void>(addEffect("screenGlobalIllumination", std::make_shared<ScreenGlobalIllumination3D>(device)));
    static_cast<void>(addAntialiasing("temporal", std::make_shared<TemporalAntialiasing3D>(device)));
    static_cast<void>(addAntialiasing("fxaa", std::make_shared<Fxaa3D>(device)));
    static_cast<void>(addAntialiasing("smaa", std::make_shared<Smaa3D>(device)));
    static_cast<void>(addPostEffect("bloom", std::make_shared<Bloom3D>(device)));
    static_cast<void>(addPostEffect("lensFlares", std::make_shared<LensFlares3D>(device)));
    static_cast<void>(addPostEffect("lightShafts", std::make_shared<LightShafts3D>(device)));
    static_cast<void>(addPostEffect("depthOfField", std::make_shared<DepthOfField3D>(device)));
    static_cast<void>(addPostEffect("motionBlur", std::make_shared<MotionBlur3D>(device)));
    static_cast<void>(addPostEffect("radialBlur", std::make_shared<RadialBlur3D>(device)));
    static_cast<void>(addPostEffect("lens", std::make_shared<Lens3D>(device)));
    static_cast<void>(addPostEffect("edgeLines", std::make_shared<EdgeLines3D>(device)));
    static_cast<void>(addPostEffect("afterimage", std::make_shared<Afterimage3D>(device)));
    static_cast<void>(addPostEffect("mirror", std::make_shared<Mirror3D>(device)));
    static_cast<void>(addPostEffect("pixelation", std::make_shared<Pixelation3D>(device)));
    static_cast<void>(addPostEffect("blur", std::make_shared<Blur3D>(device)));
    static_cast<void>(addPostEffect("colorLook", std::make_shared<ColorLook3D>(device)));
    static_cast<void>(addPostEffect("posterize", std::make_shared<Posterize3D>(device)));
    static_cast<void>(addPostEffect("halftone", std::make_shared<Halftone3D>(device)));
    static_cast<void>(addPostEffect("ascii", std::make_shared<Ascii3D>(device)));
    static_cast<void>(addPostEffect("glitch", std::make_shared<Glitch3D>(device)));
    static_cast<void>(addPostEffect("crt", std::make_shared<Crt3D>(device)));
    static_cast<void>(addPostEffect("flashReduction", std::make_shared<FlashReduction3D>(device)));
    static_cast<void>(addPostEffect("colorVision", std::make_shared<ColorVision3D>(device)));
    static_cast<void>(addDebugDrawer("lights3d", [](DebugDraw3D& draw) { State::drawLights(draw); }));
    static_cast<void>(addDebugDrawer("bounds3d", [](DebugDraw3D& draw) { State::drawBounds(draw); }));
    static_cast<void>(addDebugDrawer("shadows3d", [this](DebugDraw3D& draw) { state->markShadows(draw); }));
    for (const std::string_view name : State::kBuiltInToneMappings) {
        static_cast<void>(State::connect<graphics::Shader>(state->toneMappings, std::string(name), graphics::Shader(), {}, "tone mapping"));
    }
}

void Renderer3D::stop() noexcept {
    if (!state) {
        return;
    }

    const std::optional<State::QualityChange> change = std::exchange(state->qualityChange, std::nullopt);
    state->removeDebugDrawers();
    state.reset();
    if (change && change->done) {
        change->done(false);
    }
}

bool Renderer3D::isRunning() const noexcept {
    return state != nullptr;
}

void Renderer3D::requireRunning() const {
    if (!state) {
        throw std::logic_error("The 3D renderer draws only while its plugin runs.");
    }
}

// The view takes everything from its camera before it joins the frame, so a camera that cannot draw leaves no entry behind. A stereo camera draws a view for each eye, which lay out on its area by the layout of its stereo, and both eyes are checked before either joins the frame.
// The checks of a camera that every view of it takes, which return the format of its light and the samples of its pixels.
std::pair<gpu::Device::PixelFormat, int> Renderer3D::State::checkCamera(const Camera3D& camera) {
    camera.checkLogarithmicDepth();
    camera.checkEffects();
    camera.checkBackground();
    Camera3D::checkLodFadeDuration(camera.lodFadeDuration);
    checkEffects(camera);
    checkAntialiasing(camera);
    checkPostEffects(camera);
    checkToneMapping(camera);
    checkDebugView(camera.debugView);
    ClipPlanes3D::check(camera.clipPlanes);
    const gpu::Device::PixelFormat format = chooseFormat(camera);
    const int fitting = gathersSamples(camera) ? 1 : deviceSupport.getDefaultSamples(format);
    const int samples = camera.samples.value_or(fitting);
    Camera3D::checkSamples(samples);
    if (!deviceSupport.drawsSamples(samples, format)) {
        throw std::invalid_argument(std::format("This device draws no {} samples in the formats of this 3D view. Leave the samples of the camera unset for the count the device draws, {}.", samples, fitting));
    }

    return {format, samples};
}

// A tile of a capture places itself in the whole image in the pixels that the view draws at its resolution scale, which a capture rounds so 64 pixels of the image draw a whole number of pixels.
ViewTile3D Renderer3D::State::scaleTile(const ViewTile3D& tile, float scale) noexcept {
    const auto scaled = [scale](int side) { return static_cast<int>(std::lround(static_cast<float>(side) * scale)); };
    return {.x = scaled(tile.x), .y = scaled(tile.y), .width = std::max(1, scaled(tile.width)), .height = std::max(1, scaled(tile.height)), .reach = scaled(tile.reach), .capture = tile.capture};
}

// The effects of a tile of a capture count the frames of the tile, so every tile draws the same noise and jitter in the same frame of its own, and the effects of a view of the screen count the frames of its slot, so a view draws the same sequence from its first frame whatever the engine drew before it.
std::uint64_t Renderer3D::State::getEffectFrame(const View& view) noexcept {
    return view.capture != 0 ? view.tileFrame : view.slotFrame;
}

// The projection of a part of the whole image: the rows of clip space along x and y scale the part to the range from -1 to 1 and move its middle to the middle, times the row of w so the move holds at every depth, as the jitter of a camera does. The rows of an image run down from its top, and y runs up in clip space.
math::Mat4 Renderer3D::State::cropProjection(const math::Mat4& projection, const math::Rect2D& part, int width, int height) noexcept {
    const float scaleX = static_cast<float>(width) / part.width;
    const float scaleY = static_cast<float>(height) / part.height;
    const float middleX = 2.0F * (part.x + part.width * 0.5F) / static_cast<float>(width) - 1.0F;
    const float middleY = 1.0F - 2.0F * (part.y + part.height * 0.5F) / static_cast<float>(height);
    math::Mat4 cropped = projection;
    for (std::size_t column = 0; column < 4; ++column) {
        const float w = projection.values[column * 4 + 3];
        cropped.values[column * 4] = scaleX * (projection.values[column * 4] - middleX * w);
        cropped.values[column * 4 + 1] = scaleY * (projection.values[column * 4 + 1] - middleY * w);
    }

    return cropped;
}

// The tiles cover the image in rows from its top-left corner, each core at most a tile on a side, and each part reaches the guard band past its core within the image, since the whole image shows nothing past its edges.
void Renderer3D::State::planCapture(CaptureJob& job, int tileSize) {
    const auto band = static_cast<float>(kGuardBand);
    const auto width = static_cast<float>(job.width);
    const auto height = static_cast<float>(job.height);
    for (int top = 0; top < job.height; top += tileSize) {
        for (int left = 0; left < job.width; left += tileSize) {
            const math::Rect2D core{static_cast<float>(left), static_cast<float>(top), static_cast<float>(std::min(tileSize, job.width - left)), static_cast<float>(std::min(tileSize, job.height - top))};
            const float partLeft = std::max(0.0F, core.x - band);
            const float partTop = std::max(0.0F, core.y - band);
            const float partRight = std::min(width, core.x + core.width + band);
            const float partBottom = std::min(height, core.y + core.height + band);
            job.tiles.push_back({.core = core, .part = {partLeft, partTop, partRight - partLeft, partBottom - partTop}});
        }
    }
}

// The sentences of what the capture changes: the exposure that holds, the resolution scale that meets on whole pixels, the viewport and the scissor it leaves out, and what each effect, antialiasing and effect of the lens of the camera changes within the reach of a tile.
std::vector<std::string> Renderer3D::State::describeCapture(const CaptureJob& job, const Camera3D& camera) const {
    std::vector<std::string> changes;
    if (job.adapts) {
        changes.emplace_back("The automatic exposure measures the whole view once and holds in every tile.");
    }

    if (const float asked = findScale(camera, job.height); job.scale != asked) {
        changes.push_back(std::format("The capture draws at the resolution scale {} instead of {}, so its tiles meet on whole pixels.", job.scale, asked));
    }

    if (camera.viewport != math::Rect2D{0.0F, 0.0F, 1.0F, 1.0F} || camera.scissor) {
        changes.emplace_back("The capture draws the whole view of the camera, without its viewport and its scissor.");
    }

    for (const std::string& name : camera.effects) {
        std::ranges::move(effects.find(name)->second->value->getTileChanges(job.reach), std::back_inserter(changes));
    }

    if (!camera.antialiasing.empty()) {
        std::ranges::move(antialiasings.find(camera.antialiasing)->second->value->getTileChanges(job.reach), std::back_inserter(changes));
    }

    for (const Camera3D::PostEffect& effect : camera.post.effects) {
        std::ranges::move(postEffects.find(effect.name)->second->value->getTileChanges(job.reach, effect.settings), std::back_inserter(changes));
    }

    return changes;
}

// The capture that runs adds the view of its step to the frame: the whole view at a size within `kExposureSide`, which measures the exposure and what the effects of every tile share, or its tile with the guard band, through the projection of that part of the whole image, into a target of the size of the part.
void Renderer3D::State::drawCapture(CaptureJob& job, graphics::FrameSource& source) {
    if (job.step == CaptureStep::Read) {
        readCapture(job);
        return;
    }

    if (job.step == CaptureStep::Reading) {
        return;
    }

    static_cast<void>(followOrigin(*job.world, job.origin, job.camera));
    const bool measures = job.step == CaptureStep::Measure;
    const CaptureTile whole{.core = {0.0F, 0.0F, static_cast<float>(job.width), static_cast<float>(job.height)}, .part = {0.0F, 0.0F, static_cast<float>(job.width), static_cast<float>(job.height)}};
    const CaptureTile& tile = measures ? whole : job.tiles[job.tile];
    const float shrink = measures ? std::min(1.0F, static_cast<float>(kExposureSide) / static_cast<float>(std::max(job.width, job.height))) : 1.0F;
    const int width = std::max(1, static_cast<int>(std::lround(tile.part.width * shrink)));
    const int height = std::max(1, static_cast<int>(std::lround(tile.part.height * shrink)));
    const math::Vec2 kept = job.target.isValid() ? job.target.getSize() : math::Vec2{};
    if (static_cast<int>(kept.x) != width || static_cast<int>(kept.y) != height) {
        job.target = device.createRenderTarget(width, height, {}, {.announcesLoss = false});
    }

    const auto [format, samples] = checkCamera(job.camera);
    const math::Vec2 size{static_cast<float>(width), static_cast<float>(height)};
    const math::Mat4 wholeProjection = job.camera.getProjectionMatrix({static_cast<float>(job.width), static_cast<float>(job.height)}, depth.depthRange, depth.reversedDepth);
    const Sight sight{
        .camera = &job.camera,
        .position = job.camera.position,
        .width = width,
        .height = height,
        .viewMatrix = job.camera.getViewMatrix(),
        .projection = measures ? job.camera.getProjectionMatrix(size, depth.depthRange, depth.reversedDepth) : cropProjection(wholeProjection, tile.part, job.width, job.height),
        .area = {0.0F, 0.0F, size.x, size.y},
        .tile = {.x = static_cast<int>(tile.part.x), .y = static_cast<int>(tile.part.y), .width = measures ? width : job.width, .height = measures ? height : job.height, .reach = measures ? 0 : kGuardBand, .capture = job.id},
        .wholeProjection = measures ? std::nullopt : std::optional(wholeProjection),
        .capture = job.number,
        .tileFrame = job.frames,
        .lockedExposure = job.exposure,
        .measuresWhole = measures,
    };
    captureInto(job.target, math::Color::transparent(), [&] { composer.addEntry(source, addView(job.world, sight, {0.0F, 0.0F, size.x, size.y}, samples, format), 0); });
}

// The read of a tile lands on the frame thread, where the core of the tile goes into its place in the image, and the next tile or the end of the capture follows. A read of a capture that left, since its owner ended, lands on nothing.
void Renderer3D::State::readCapture(CaptureJob& job) {
    job.step = CaptureStep::Reading;
    // clang-format off
    device.readTarget(job.target, [this, number = job.number](std::optional<graphics::Image> read, const std::string& error) {
        if (captures.empty() || captures.front().number != number) {
            return;
        }

        CaptureJob& running = captures.front();
        if (!read) {
            const CaptureCallback done = std::move(running.done);
            captures.erase(captures.begin());
            done(std::nullopt, error);
            return;
        }

        const CaptureTile& tile = running.tiles[running.tile];
        const graphics::Image::Area core{.x = static_cast<int>(tile.core.x - tile.part.x), .y = static_cast<int>(tile.core.y - tile.part.y), .width = static_cast<int>(tile.core.width), .height = static_cast<int>(tile.core.height)};
        running.image.blit(*read, core, static_cast<int>(tile.core.x), static_cast<int>(tile.core.y));
        ++running.tile;
        if (running.tile < running.tiles.size()) {
            running.step = CaptureStep::Drawing;
            running.number = ++captureNumber;
            running.frames = 0;
            running.restarts = 0;
            return;
        }

        Capture capture{.image = std::move(running.image), .tiles = static_cast<int>(running.tiles.size()), .changes = std::move(running.changes)};
        const CaptureCallback done = std::move(running.done);
        captures.erase(captures.begin());
        done(std::move(capture), {});
    }, reading.getLifetime());
    // clang-format on
}

// After a frame, the view of the whole image of a capture hands its exposure to the tiles, and a tile whose effects and antialiasing hold still, or that drew `kMaxTileFrames` frames, waits for its read.
void Renderer3D::State::finishCaptureFrame(View& view) {
    CaptureJob& job = captures.front();
    if (view.measuresWhole) {
        job.exposure = view.adapts ? view.adapted[view.adaptedIndex] : graphics::RenderTarget{};
        view.adapted = {};
        job.step = CaptureStep::Drawing;
        job.number = ++captureNumber;
        job.frames = 0;
        job.restarts = 0;
        return;
    }

    // A tile waits for every sample of its paths, unless the world goes on changing under it.
    if (view.tracer && view.tracer->isGathering()) {
        job.restarts += view.tracer->startedOver() ? 1U : 0U;
        if (job.restarts < kMaxTileFrames) {
            return;
        }
    }

    ++job.frames;
    if (!view.settling || job.frames >= kMaxTileFrames) {
        job.step = CaptureStep::Read;
    }
}

// After a frame, a preparation whose view waited for a pipeline counts its frames again, and the second eye of a pair, which comes after the first, only starts the count over. The view belongs to the preparation in front, or to one that a callback of the frame ended.
void Renderer3D::State::finishPreparedFrame(const View& view) {
    if (preparations.empty() || preparations.front().number != view.capture) {
        return;
    }

    PreparationJob& job = preparations.front();
    const bool second = view.partner && view.leader == *view.partner;
    if (view.waiting) {
        job.ready = 0;
    } else if (!second) {
        ++job.ready;
    }
}

const Quality3D& Renderer3D::State::getPlannedQuality(const View& view) const noexcept {
    return view.prepares && qualityChange ? qualityChange->value : quality;
}

// Another filter of the shadows takes other variants of the surfaces and the casters, so each view that the app draws with shadows while the change waits prepares once for every set of programs, and a view of the app that comes later joins them. The captures, the picks, the faces of the probes and the cells wait for their pipelines on their own.
void Renderer3D::State::prepareQuality() {
    if (!qualityChange || qualityChange->value.shadows.filter == quality.shadows.filter) {
        return;
    }

    qualityChange->collected = true;
    for (std::size_t index = 0; index < viewCount; ++index) {
        const View& view = views[index];
        const bool second = view.partner && view.leader == *view.partner;
        if (view.capture != 0 || view.probeFace || view.impostor || view.cells || second || !views[view.leader].shadows.hasTiles()) {
            continue;
        }

        const std::uint64_t sight = fold(getSightCamera(view).layers, view.eyeLayer == 0 ? 1U : 0U);
        const std::uint64_t programs = fold(fold(foldPrograms(view), sight), std::hash<const RenderWorld3D*>{}(view.world.get()));
        if (std::ranges::find(qualityChange->programs, programs) != qualityChange->programs.end()) {
            continue;
        }

        qualityChange->programs.push_back(programs);
        PreparationJob job{.world = view.world, .camera = view.givenCamera, .origin = view.origin, .number = ++captureNumber, .done = [](const std::string&) {}, .forQuality = true};
        job.camera.viewport = {0.0F, 0.0F, 1.0F, 1.0F};
        job.camera.scissor.reset();
        job.camera.stereo.reset();
        job.paired = view.partner.has_value();
        if (view.grouped) {
            job.group = view.group;
            job.groupProjection = view.groupProjection;
        }

        preparations.push_back(std::move(job));
    }
}

// A change takes effect before the frame plans its views, once a frame named the views that it prepares and none of them is left. The state holds no change while the callback runs, which may ask for another one.
void Renderer3D::State::finishQualityChange() {
    if (!qualityChange) {
        return;
    }

    const bool ended = qualityChange->owner.isEnded();
    const bool prepared = qualityChange->collected && std::ranges::none_of(preparations, &PreparationJob::forQuality);
    if (!ended && !prepared && qualityChange->value.shadows.filter != quality.shadows.filter) {
        return;
    }

    const QualityChange change = *std::exchange(qualityChange, std::nullopt);
    std::erase_if(preparations, [](const PreparationJob& job) { return job.forQuality; });
    if (ended) {
        return;
    }

    quality = change.value;
    shadowMapSize = 0;
    ++qualityVersion;
    startAdaptation();
    if (change.done) {
        change.done(true);
    }
}

// The quality of now takes its options of the adaptation along, which a quality with the same ones goes on with.
void Renderer3D::State::startAdaptation() {
    qualityController.start(quality.adaptive);
    takeAdaptation();
    if (qualityController.isRunning() && !device.getGpu().getCapabilities().gpuTiming && !untimedNoted) {
        untimedNoted = true;
        core::Log::info("This device does not measure the time that the GPU takes for a frame, so the adaptive quality of 3D follows the heat and the power saving of the device alone.");
    }
}

// The log names each kind of step once as it comes, and not every scale of the views.
void Renderer3D::State::takeAdaptation() {
    const QualityAdaptation3D before = std::exchange(adaptation, qualityController.getAdaptation());
    if (before.step == adaptation.step && before.reason == adaptation.reason) {
        return;
    }

    if (adaptation.step == QualityAdaptation3D::Step::None) {
        core::Log::info("The 3D views draw the whole quality of the app again.");
        return;
    }

    std::string_view step = "the views draw fewer pixels";
    if (adaptation.step == QualityAdaptation3D::Step::ReflectionProbes) {
        step = "the reflection probes draw one face in a frame";
    } else if (adaptation.step == QualityAdaptation3D::Step::LocalShadows) {
        step = "the shadows of spot and point lights take half their texels on a side";
    } else if (adaptation.step == QualityAdaptation3D::Step::SunShadows) {
        step = "the shadows of directional lights take half their texels on a side";
    }

    std::string_view reason = "the GPU takes longer for a frame than its budget";
    if (adaptation.reason == QualityAdaptation3D::Reason::Thermal) {
        reason = "the device is hot";
    } else if (adaptation.reason == QualityAdaptation3D::Reason::PowerSaving) {
        reason = "the device saves power";
    }

    core::Log::info("The adaptive quality of 3D is down to the step where {}, since {}.", step, reason);
}

// What the views of the frame drew by the values of the quality, which tells the next frame the steps that would save something. A tile of the smallest side has no texels to give.
void Renderer3D::State::noteUses() noexcept {
    qualityUses = {.reflectionProbes = quality.reflectionProbes.facesPerFrame > 1 && reflectionProbes.isFollowingQuality()};
    const std::span<const ShadowCache3D::Entry> entries = shadowCache.getEntries();
    for (std::size_t index = 0; index < viewCount; ++index) {
        const View& view = views[index];
        qualityUses.sunShadows = qualityUses.sunShadows || view.shadows.sunFollows;
        for (const ShadowPlanner3D::Request& request : view.shadows.requests) {
            const ShadowCache3D::Entry* entry = request.entry ? &entries[shadowCache.getPlaced(*request.entry)] : nullptr;
            const bool gives = entry != nullptr && !entry->light.shadowMapSize && (entry->share < 1.0F || entry->size > planner.getMinTileSize());
            qualityUses.localShadows = qualityUses.localShadows || gives;
        }
    }
}

// The captures, the cells, which keep their pictures over many frames, and the views that gather paths of light draw the whole shadows.
ShadowPlanner3D::Shares Renderer3D::State::getShadowShares(const View& view) const noexcept {
    if (view.capture != 0 || view.cells || view.traces) {
        return {};
    }

    return {.sun = adaptation.sunShadowScale, .local = adaptation.localShadowScale};
}

// The faces of a sky draw in one frame, each a view of a right angle into an image of half floats, and the environment takes them at once, so the bake that reads them in the next frame runs after they drew.
void Renderer3D::State::drawSky(SkyJob& job, graphics::FrameSource& source) {
    static_cast<void>(followOrigin(*job.world, job.origin, job.camera));
    const int side = job.resolution;
    const math::Vec2 size{static_cast<float>(side), static_cast<float>(side)};
    const auto [format, samples] = checkCamera(makeSkyCamera(job.camera, 0));
    lighting3d::Environment3D::Options options = job.environment.getOptions();
    for (std::size_t face = 0; face < kSkyFaces.size(); ++face) {
        const Camera3D camera = makeSkyCamera(job.camera, face);
        const graphics::RenderTarget target = device.createRenderTarget(side, side, {.filter = graphics::Texture::Filter::Linear}, {.colors = {gpu::Device::PixelFormat::Rgba16Float}});
        const Sight sight{.camera = &camera, .position = camera.position, .width = side, .height = side, .viewMatrix = camera.getViewMatrix(), .projection = camera.getProjectionMatrix(size, depth.depthRange, depth.reversedDepth), .area = {0.0F, 0.0F, size.x, size.y}, .feedsWorld = true};
        captureInto(target, math::Color::transparent(), [&] { composer.addEntry(source, addView(job.world, sight, sight.area, samples, format), 0); });
        options.faces[face] = target.getTexture();
    }

    options.sky = lighting3d::Environment3D::Sky::Faces;
    job.environment.setOptions(options);
}

// A probe or a grid that cannot draw ends with the sentence that says why, and the others go on.
void Renderer3D::State::drawProbes(graphics::FrameSource& source, bool whole) {
    // clang-format off
    const auto drawFaces = [&](auto& owner, const auto&... options) {
        try {
            for (const ProbeFace3D& face : owner.takeFaces(whole, options...)) {
                drawProbeFace(face, source);
            }
        } catch (const std::invalid_argument& error) {
            owner.fail(error.what());
        }
    };
    // clang-format on
    drawFaces(reflectionProbes, std::min(quality.reflectionProbes.facesPerFrame, adaptation.facesPerFrame));
    drawFaces(lightProbeGrids);
}

// A face of a capture draws as the face of a sky does, from the place where the capture started, so a probe that moves meanwhile shows one place in all its faces.
void Renderer3D::State::drawProbeFace(const ProbeFace3D& face, graphics::FrameSource& source) {
    Camera3D placed;
    placed.position = (face.place - face.world->getOrigin()).toVec3();
    placed.nearPlane = face.nearPlane;
    placed.farPlane = face.farPlane;
    placed.layers = face.layers;
    placed.clear = face.world->getEnvironment() ? Camera3D::Clear::Environment : Camera3D::Clear::Color;
    placed.clearColor = face.clearColor;

    const Camera3D camera = makeSkyCamera(placed, face.slot.index % ProbeFace3D::kFaces);
    const math::Vec2 size = face.target.getSize();
    const auto [format, samples] = checkCamera(camera);
    const Sight sight{.camera = &camera, .position = camera.position, .width = face.target.getWidth(), .height = face.target.getHeight(), .viewMatrix = camera.getViewMatrix(), .projection = camera.getProjectionMatrix(size, depth.depthRange, depth.reversedDepth), .area = {0.0F, 0.0F, size.x, size.y}, .feedsWorld = true, .probeFace = face.slot};
    captureInto(face.target, math::Color::transparent(), [&] { composer.addEntry(source, addView(face.world, sight, sight.area, samples, format), 0); });
    ++(face.slot.owner == ProbeFace3D::Slot::Owner::ReflectionProbe ? stats.reflectionProbeFaces : stats.lightProbeFaces);
}

void Renderer3D::State::checkImpostor(const Mesh3D& mesh, const std::vector<Material3D>& materials) const {
    if (!mesh.isValid() || materials.empty() || !std::ranges::all_of(materials, &Material3D::isValid)) {
        throw std::invalid_argument("An impostor needs the mesh of a model and its materials.");
    }

    constexpr std::array<std::string_view, 1> kMask{"mask"};
    const Features3D& features = shaders.getFeatures();
    std::optional<std::string_view> missing = features.findMissingPackage("impostorbake3d");
    if (!missing) {
        missing = features.findMissing(kMask);
    }

    if (missing) {
        throw std::invalid_argument(Features3D::describeMissing(*missing));
    }

    if (!deviceSupport.samplesDepth() || !device.getGpu().getCapabilities().getFormat(gpu::Device::PixelFormat::Rgba16Float).render) {
        throw std::invalid_argument("This device samples no depth image of 3D views or draws into no images of half floats, which the bake of an impostor needs. Bake the impostor with \"haylen app bake impostors\" instead.");
    }

    for (const MeshData3D::Submesh& submesh : mesh.getSubmeshes(0)) {
        const Material3D& material = getMaterial(materials, submesh.material);
        if (getQueue(material) > Queue::Mask) {
            throw std::invalid_argument("An impostor holds one surface at each of its points, so it takes no material that shows what lies behind it. Give the material the alpha mode \"mask\" or \"opaque\".");
        }

        if (!material.hasShader()) {
            continue;
        }

        Material3D::Options look = material.getOptions();
        const std::uint64_t surface = getSurfaceBits(mesh, material, getPipelineBits(mesh, material, false, false));
        static_cast<void>(getVariant(look.shader, surface & ~(kLayoutBits | kContourNormalsBit), Pass::Surfaces));
        look.model = Material3D::Model::Unlit;
        static_cast<void>(getVariant(look.shader, getPipelineBits(mesh, Material3D::create(look), false, false) & kMeshVariantBits, Pass::View));
    }
}

// The views of impostors land in no image of the app, so the entries of all of them go into one small target that nobody reads.
void Renderer3D::State::drawImpostors(graphics::FrameSource& source) {
    impostors.deliver();
    try {
        const std::vector<ImpostorBakes3D::Cell> cells = impostors.takeCells();
        if (cells.empty()) {
            return;
        }

        if (!impostorTarget.isValid()) {
            impostorTarget = device.createRenderTarget(kPreparedSide, kPreparedSide, {}, {.announcesLoss = false});
        }

        stillParameters = parameters;
        stillParameters.remove(Wind3D::kCollection);
        const auto [format, samples] = checkCamera(cells.front().camera);
        // clang-format off
        captureInto(impostorTarget, math::Color::transparent(), [&] {
            for (const ImpostorBakes3D::Cell& cell : cells) {
                const auto side = static_cast<float>(cell.side);
                const Sight sight{.camera = &cell.camera, .position = cell.camera.position, .width = cell.side, .height = cell.side, .viewMatrix = cell.camera.getViewMatrix(), .projection = cell.camera.getProjectionMatrix({side, side}, depth.depthRange, depth.reversedDepth), .area = {0.0F, 0.0F, side, side}, .feedsWorld = true, .impostor = cell.slot};
                composer.addEntry(source, addView(cell.world, sight, sight.area, samples, format), 0);
            }
        });
        // clang-format on
    } catch (const std::invalid_argument& error) {
        impostors.fail(error.what());
    }
}

// A preparation draws the world as a view of a capture does, away from the views of the app, into a small target that nobody reads, and the two eyes of a pair both draw there, since only what they compile counts. Its tile names no capture, so its effects leave what they measured for the capture that runs as it is.
void Renderer3D::State::drawPreparation(PreparationJob& job, graphics::FrameSource& source) {
    if (!job.target.isValid()) {
        job.target = device.createRenderTarget(kPreparedSide, kPreparedSide, {}, {.announcesLoss = false});
    }

    const math::DVec3 moved = followOrigin(*job.world, job.origin, job.camera);
    if (job.group && moved != math::DVec3{}) {
        job.group->shiftOrigin(moved);
    }

    constexpr auto kSide = static_cast<float>(kPreparedSide);
    const auto [format, samples] = checkCamera(job.camera);
    Sight sight{
        .camera = &job.camera,
        .position = job.camera.position,
        .width = kPreparedSide,
        .height = kPreparedSide,
        .viewMatrix = job.camera.getViewMatrix(),
        .projection = job.camera.getProjectionMatrix({kSide, kSide}, depth.depthRange, depth.reversedDepth),
        .area = {0.0F, 0.0F, kSide, kSide},
        .tile = {.width = kPreparedSide, .height = kPreparedSide},
        .capture = job.number,
        .prepares = true,
        .group = job.group ? &*job.group : nullptr,
        .groupProjection = job.groupProjection,
    };
    // clang-format off
    captureInto(job.target, math::Color::transparent(), [&] {
        const std::size_t first = addView(job.world, sight, sight.area, samples, format);
        composer.addEntry(source, first, 0);
        if (job.paired) {
            sight.leader = first;
            const std::size_t second = addView(job.world, sight, sight.area, samples, format);
            composer.addEntry(source, second, 0);
            pairEyes(first, second);
        }
    });
    // clang-format on
}

// A face of a sky looks along an axis of the world from the position of the camera through a square of a right angle, and keeps the light of the world as it is, in an image of half floats without the curve of sRGB.
Camera3D Renderer3D::State::makeSkyCamera(const Camera3D& camera, std::size_t face) {
    const auto& [forward, up] = kSkyFaces[face];
    const math::Vec3 right = math::Vec3::cross(forward, up);
    Camera3D view = camera;
    view.rotation = math::Quat::fromMatrix(math::Mat3::fromColumns(right, up, -forward));
    view.projection = Camera3D::Projection::Perspective;
    view.fieldOfView = math::Math::kPi / 2.0F;
    view.fovAxis = Camera3D::FovAxis::Vertical;
    view.physical.reset();
    view.exposure = 1.0F;
    view.autoExposure.reset();
    view.stereo.reset();
    view.viewport = math::Rect2D{0.0F, 0.0F, 1.0F, 1.0F};
    view.scissor.reset();
    view.jitter = {};
    view.effects.clear();
    view.antialiasing.clear();
    view.post = {};
    view.post.toneMapping = "none";
    view.samples.reset();
    view.resolutionScale = 1.0F;
    view.renderHeight.reset();
    view.colorFormat = gpu::Device::PixelFormat::Rgba16Float;
    view.outputColorSpace = graphics::Texture::ColorSpace::Linear;
    return view;
}

void Renderer3D::capture(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, const CaptureOptions& options, CaptureCallback done, core::Lifetime owner) {
    requireRunning();
    State& current = *state;
    if (!world) {
        throw std::invalid_argument("A capture of a 3D view needs a render world to draw.");
    }

    if (camera.stereo) {
        throw std::invalid_argument("A capture draws one view, so it takes a camera without stereo.");
    }

    if (options.width < 1 || options.height < 1 || options.width > graphics::Image::kMaxSide || options.height > graphics::Image::kMaxSide) {
        throw std::invalid_argument(std::format("A capture of a 3D view must be from 1 to {} pixels on a side.", graphics::Image::kMaxSide));
    }

    // The resolution scale rounds to a 64th, so the tiles, which start at multiples of 64 pixels, start on whole pixels of the views that draw them.
    camera.checkScale();
    const float asked = State::findScale(camera, options.height);
    const float scale = std::max(1.0F, std::round(asked * static_cast<float>(kTileAlignment))) / static_cast<float>(kTileAlignment);
    const int largest = current.device.getGpu().getCapabilities().maxImageSize;
    const int fitting = static_cast<int>(std::floor((static_cast<float>(largest) / std::max(scale, 1.0F) - 2.0F * kGuardBand) / kTileAlignment)) * kTileAlignment;
    if (fitting < kTileAlignment) {
        throw std::invalid_argument(std::format("This device holds images of {} pixels on a side, too few for a tile of a capture with its guard band at the resolution scale {}. Lower the resolution scale of the camera.", largest, scale));
    }

    const int tileSize = options.tileSize == 0 ? std::min(kTileSize, fitting) : options.tileSize;
    if (tileSize < kTileAlignment || tileSize > fitting || tileSize % kTileAlignment != 0) {
        throw std::invalid_argument(std::format("The tile size of a capture must be a multiple of {} from {} to {}, the largest tile that this device draws with its guard band at the resolution scale {}.", kTileAlignment, kTileAlignment, fitting, scale));
    }

    Camera3D drawn = camera;
    drawn.viewport = {0.0F, 0.0F, 1.0F, 1.0F};
    drawn.scissor.reset();
    drawn.resolutionScale = scale;
    drawn.renderHeight.reset();
    static_cast<void>(current.checkCamera(drawn));

    const math::DVec3 origin = world->getOrigin();
    State::CaptureJob job{.world = std::move(world), .camera = drawn, .origin = origin, .width = options.width, .height = options.height, .scale = scale, .reach = static_cast<int>(std::lround(static_cast<float>(kGuardBand) * scale))};
    job.step = State::CaptureStep::Measure;
    job.adapts = current.canAdapt(drawn);
    job.id = ++current.captureNumber;
    job.number = job.id;
    job.image = graphics::Image(options.width, options.height);
    job.changes = current.describeCapture(job, camera);
    job.done = owner.guard(std::move(done));
    job.owner = owner;
    State::planCapture(job, tileSize);
    current.captures.push_back(std::move(job));
    current.shaders.preload();
}

void Renderer3D::capturePanorama(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, const PanoramaOptions& options, CaptureCallback done, core::Lifetime owner) {
    requireRunning();
    PanoramaCapture3D::start(*this, state->jobs, std::move(world), camera, options, std::move(done), std::move(owner));
}

void Renderer3D::captureSky(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, lighting3d::Environment3D environment, const SkyOptions& options, SkyCallback done, core::Lifetime owner) {
    requireRunning();
    State& current = *state;
    if (!world) {
        throw std::invalid_argument("A capture of a sky needs a render world to draw.");
    }

    if (options.resolution < 1 || options.resolution > lighting3d::Environment3D::kMaxResolution) {
        throw std::invalid_argument(std::format("The resolution of a captured sky must be from 1 to {} pixels.", lighting3d::Environment3D::kMaxResolution));
    }

    if (camera.obliquePlane) {
        throw std::invalid_argument("A sky looks in every direction, so the camera that captures it takes no oblique plane.");
    }

    if (camera.clear == Camera3D::Clear::Image) {
        throw std::invalid_argument("A sky looks in every direction, so the camera that captures it clears to a color instead of a background image, which fits one view.");
    }

    static_cast<void>(current.checkCamera(State::makeSkyCamera(camera, 0)));
    const math::DVec3 origin = world->getOrigin();
    current.skies.push_back({.world = std::move(world), .camera = camera, .origin = origin, .environment = std::move(environment), .resolution = options.resolution, .done = owner.guard(std::move(done)), .owner = owner});
    current.shaders.preload();
}

void Renderer3D::bakeImpostor(const Mesh3D& mesh, std::vector<Material3D> materials, const Impostor3D::Options& options, ImpostorCallback done, core::Lifetime owner) {
    requireRunning();
    State& current = *state;
    current.checkImpostor(mesh, materials);
    bool streams = mesh.isStreamed();
    std::uint64_t digest = 0;
    for (const Material3D& material : materials) {
        streams = current.foldSurface(digest, mesh, material) || streams;
    }

    current.impostors.add({.mesh = mesh, .materials = std::move(materials), .options = options, .streams = streams}, std::move(done), std::move(owner));
    current.shaders.preload();
}

bool Renderer3D::canBakeLightmaps() const noexcept {
    return TraceScene3D::canTrace(state->device.getGpu().getCapabilities());
}

void Renderer3D::bakeLightmap(std::shared_ptr<RenderWorld3D> world, MeshInstance3D instance, LightmapBake3D options, LightmapCallback done, LightmapProgress progress, core::Lifetime owner) {
    requireRunning();
    State& current = *state;
    if (!world) {
        throw std::invalid_argument("A lightmap bakes in the world that holds its mesh.");
    }

    if (!canBakeLightmaps()) {
        throw std::invalid_argument(std::string(kUnbakedLightmaps));
    }

    if (const std::optional<std::string_view> missing = current.shaders.getFeatures().findMissingPackage("lightmapbake3d")) {
        throw std::invalid_argument(Features3D::describeMissing(*missing));
    }

    current.lightmapBakes.add(std::move(world), instance, std::move(options), std::move(done), std::move(progress), std::move(owner));
    current.shaders.preload();
}

void Renderer3D::prepareWorld(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, PrepareCallback done, core::Lifetime owner) {
    requireRunning();
    State& current = *state;
    if (!world) {
        throw std::invalid_argument("The preparation of a 3D world needs a render world.");
    }

    if (camera.stereo) {
        throw std::invalid_argument("The preparation of a 3D world draws one view, so it takes a camera without stereo.");
    }

    Camera3D drawn = camera;
    drawn.viewport = {0.0F, 0.0F, 1.0F, 1.0F};
    drawn.scissor.reset();
    static_cast<void>(current.checkCamera(drawn));
    const math::DVec3 origin = world->getOrigin();
    current.preparations.push_back({.world = std::move(world), .camera = std::move(drawn), .origin = origin, .number = ++current.captureNumber, .done = owner.guard(std::move(done)), .owner = owner});
    current.shaders.preload();
}

// A preparation ends in the frame after its last view drew, and the next one starts in the same frame.
void Renderer3D::State::drawPreparations(graphics::FrameSource& source) {
    if (!preparations.empty() && preparations.front().ready >= kPreparedFrames) {
        const PrepareCallback done = std::move(preparations.front().done);
        preparations.erase(preparations.begin());
        done({});
    }

    if (preparations.empty()) {
        return;
    }

    try {
        drawPreparation(preparations.front(), source);
    } catch (const std::invalid_argument& error) {
        const PrepareCallback done = std::move(preparations.front().done);
        preparations.erase(preparations.begin());
        done(error.what());
    }
}

void Renderer3D::pick(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, const PickOptions& options, PickCallback done, core::Lifetime owner) {
    requireRunning();
    State& current = *state;
    if (!world) {
        throw std::invalid_argument("A pick needs a render world to look into.");
    }

    if (camera.stereo) {
        throw std::invalid_argument("A pick looks through one view, so it takes a camera without stereo.");
    }

    if (!(options.pixels.x >= 1.0F) || !(options.pixels.y >= 1.0F) || !std::isfinite(options.pixels.x) || !std::isfinite(options.pixels.y)) {
        throw std::invalid_argument("The view that a pick looks through must be at least a pixel on each side.");
    }

    if (!(options.minAlpha >= 0.0F && options.minAlpha <= 1.0F)) {
        throw std::invalid_argument("The least alpha of a pick must be a number from 0 to 1.");
    }

    if (!current.deviceSupport.samplesDepth()) {
        throw std::invalid_argument("This device samples no depth image of 3D views, which the surfaces of a pick draw with. Cast a ray into the render world instead.");
    }

    Camera3D drawn = State::makePickCamera(camera, options.layers);
    static_cast<void>(current.checkCamera(drawn));
    const math::Rect2D area = camera.getViewArea(options.destination);
    const bool seen = area.contains(options.point) && (!camera.scissor || State::placePart(*camera.scissor, options.destination).contains(options.point));
    const math::DVec3 origin = world->getOrigin();
    State::PickJob job{.world = std::move(world), .camera = std::move(drawn), .origin = origin, .minAlpha = options.minAlpha, .number = ++current.captureNumber, .step = seen ? State::PickStep::Drawing : State::PickStep::Ended, .done = owner.guard(std::move(done)), .owner = owner};
    if (seen) {
        job.ray = camera.getRay(options.point, options.destination);
        job.width = static_cast<int>(std::lround(options.pixels.x));
        job.height = static_cast<int>(std::lround(options.pixels.y));
        const math::Vec2 middle{(options.point.x - area.x) / area.width * static_cast<float>(job.width), (options.point.y - area.y) / area.height * static_cast<float>(job.height)};
        job.pixel = {middle.x - 0.5F, middle.y - 0.5F, 1.0F, 1.0F};
    }

    current.picks.push_back(std::move(job));
    current.shaders.preload();
}

// A pick sees the surfaces alone, so its camera keeps where it looks and what it sees, without the light, the effects and the images of a view.
Camera3D Renderer3D::State::makePickCamera(const Camera3D& camera, std::uint32_t layers) {
    Camera3D view = camera;
    view.layers = camera.layers & layers;
    view.exposure = 1.0F;
    view.autoExposure.reset();
    view.viewport = math::Rect2D{0.0F, 0.0F, 1.0F, 1.0F};
    view.scissor.reset();
    view.clear = Camera3D::Clear::Color;
    view.background = {};
    view.environment.reset();
    view.fog.reset();
    view.occlusionCulling = false;
    view.depthPrepass = false;
    view.transparency = Camera3D::Transparency::Sorted;
    view.jitter = {};
    view.antialiasing.clear();
    view.samples = 1;
    view.resolutionScale = 1.0F;
    view.renderHeight.reset();
    view.colorFormat.reset();
    view.effects.clear();
    view.post = {};
    return view;
}

// The picks that ended answer before the others draw, since an answer may ask for a pick. Every pick that draws takes a view of its own in the same frame, and the entries of the views join a target of one texel that nobody reads.
void Renderer3D::State::drawPicks(graphics::FrameSource& source) {
    std::vector<PickJob> ended;
    for (PickJob& job : picks) {
        if (job.step == PickStep::Ended) {
            ended.push_back(std::move(job));
        }
    }

    std::erase_if(picks, [](const PickJob& job) { return job.step == PickStep::Ended; });
    for (const PickJob& job : ended) {
        job.done(std::nullopt, job.error);
    }

    if (std::ranges::none_of(picks, [](const PickJob& job) { return job.step == PickStep::Drawing; })) {
        return;
    }

    preparePickImages();
    // clang-format off
    captureInto(pickTarget, math::Color::transparent(), [&] {
        for (PickJob& job : picks) {
            if (job.step == PickStep::Drawing) {
                drawPick(job, source);
            }
        }
    });
    // clang-format on
}

void Renderer3D::State::followOrigin(PickJob& job) {
    const math::DVec3 offset = followOrigin(*job.world, job.origin, job.camera);
    job.ray.origin = offset.rebase(job.ray.origin);
}

math::DVec3 Renderer3D::State::followOrigin(const RenderWorld3D& world, math::DVec3& origin, Camera3D& camera) {
    const math::DVec3 offset = world.getOrigin() - origin;
    origin = world.getOrigin();
    if (offset != math::DVec3{}) {
        camera.shiftOrigin(offset);
    }

    return offset;
}

// A pick adds a view of the one pixel around its point, whose projection is that of the whole view cut to the pixel, so the surfaces keep the levels of detail and the sizes on the screen that the whole view shows. A camera that cannot draw anymore ends the pick with the sentence that says why.
void Renderer3D::State::drawPick(PickJob& job, graphics::FrameSource& source) {
    constexpr math::Rect2D kPixel{0.0F, 0.0F, 1.0F, 1.0F};
    followOrigin(job);
    try {
        const auto [format, samples] = checkCamera(job.camera);
        const math::Mat4 wholeProjection = job.camera.getProjectionMatrix({static_cast<float>(job.width), static_cast<float>(job.height)}, depth.depthRange, depth.reversedDepth);
        const Sight sight{
            .camera = &job.camera,
            .position = job.camera.position,
            .viewMatrix = job.camera.getViewMatrix(),
            .projection = cropProjection(wholeProjection, job.pixel, job.width, job.height),
            .area = kPixel,
            .tile = {.x = static_cast<int>(job.pixel.x), .y = static_cast<int>(job.pixel.y), .width = job.width, .height = job.height, .capture = job.number},
            .wholeProjection = wholeProjection,
            .capture = job.number,
            .picks = true,
        };
        composer.addEntry(source, addView(job.world, sight, kPixel, samples, format), 0);
    } catch (const std::invalid_argument& error) {
        job.error = error.what();
        job.step = PickStep::Ended;
    }
}

// The passes of picks draw through one depth of two texels, one for the number of the nearest surface and one for its distance, and the shaders of the masks declare the depth of their view, which stays empty.
void Renderer3D::State::preparePickImages() {
    if (pickDepth.isValid()) {
        return;
    }

    pickTarget = device.createRenderTarget(1, 1, {}, {.announcesLoss = false});
    pickDepth = device.makeImage({.width = 2, .height = 1, .format = deviceSupport.getStencilDepthFormat().value_or(deviceSupport.getDepthFormat()), .kind = gpu::Device::ImageKind::DepthStencil, .label = "haylen-pick3d-depth"});
    pickScene = device.makeImage({.width = 1, .height = 1, .format = deviceSupport.getDepthFormat(), .kind = gpu::Device::ImageKind::DepthStencil, .label = "haylen-pick3d-scene"});
}

// Every surface that the pixel may see takes a number of its own, the surfaces of the overlays after the others, as the view orders them.
void Renderer3D::State::collectPicked(View& view) {
    PickJob& job = *std::ranges::find(picks, view.capture, &PickJob::number);
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(view.viewProjection, depth.depthRange);
    view.pickDraws.clear();
    job.surfaces.clear();
    collectPickedCaps(view, job, instances, frustum);
    for (const Draw& draw : view.draws) {
        if (!coversMask(view, instances, draw) || isCloud(instances, draw)) {
            continue;
        }

        for (std::uint32_t member = 0; member < draw.copies; ++member) {
            const std::uint32_t place = draw.copies > 1 ? view.stream.runPlaces[draw.first + member] : draw.place;
            const Draw taken = takeCopy(draw, instances, member, place);
            addPicked(view, job, std::span(&taken, 1), instances, frustum);
        }
    }
}

// The draws of a cap mark the body once for each range of its copies, then draw its face.
void Renderer3D::State::collectPickedCaps(View& view, PickJob& job, const RenderWorld3D::Instances& instances, const math::Frustum3D& frustum) {
    std::vector<Draw> group;
    std::size_t begin = 0;
    while (begin < view.capDraws.size()) {
        const std::span<const Draw> rest = std::span<const Draw>(view.capDraws).subspan(begin);
        const auto end = std::ranges::find_if(rest, [cap = rest.front().cap](const Draw& draw) { return draw.cap != cap; });
        const std::span<const Draw> draws = rest.first(static_cast<std::size_t>(end - rest.begin()));
        const auto face = std::ranges::find(draws, Part::CapFace, &Draw::part);
        const std::span<const Draw> marks = draws.first(static_cast<std::size_t>(face - draws.begin()));
        const std::span<const Draw> faces = draws.subspan(marks.size());
        for (auto mark = marks.begin(); mark != marks.end();) {
            const auto next = std::ranges::find_if(mark, marks.end(), [range = mark->range](const Draw& draw) { return draw.range != range; });
            group.assign(mark, next);
            group.insert(group.end(), faces.begin(), faces.end());
            addPicked(view, job, group, instances, frustum);
            mark = next;
        }

        begin += draws.size();
    }
}

// Each copy of a batch whose sphere in the pose of its instance reaches the pixel draws alone, from its own record. The records leave out the hidden copies and follow the order that `assignRecords` gives them, while the pick answers with the number that the app gave the copy. A blended surface whose color is fainter than the least alpha draws nothing.
void Renderer3D::State::addPicked(View& view, PickJob& job, std::span<const Draw> draws, const RenderWorld3D::Instances& instances, const math::Frustum3D& frustum) {
    const Draw& draw = draws.front();
    const std::uint32_t place = draw.place;
    const RenderWorld3D::Batch& batch = instances.batches[place];
    const std::uint32_t submesh = isCap(draw) ? view.caps[draw.cap].submesh : draw.submesh;
    const Material3D& material = getMaterial(instances.materials[place], instances.meshes[place].getSubmeshes(draw.level)[submesh].material);
    const bool fades = !isCap(draw) && material.getOptions().alphaMode == Material3D::AlphaMode::Blend && !material.hasShader();
    const float alpha = fades ? material.getOptions().baseColor.a * instances.tints[place].a : 1.0F;
    const PickedSurface surface{.instance = {.slot = instances.slots[place], .generation = instances.generations[instances.slots[place]]}, .submesh = submesh};
    if (!batch.batched) {
        if (alpha >= job.minAlpha) {
            view.pickDraws.insert(view.pickDraws.end(), draws.begin(), draws.end());
            job.surfaces.insert(job.surfaces.end(), draws.size(), surface);
        }

        return;
    }

    const bool culled = instances.culled[place] != 0;
    const math::Sphere3D sphere = view.world->getMeshSphere(place);
    const std::uint32_t first = getFirstCopy(draw, instances);
    assignRecords(instances, place);
    copiesOfRecords.resize(batch.shown);
    for (std::uint32_t copy = 0; copy < copyRecords.size(); ++copy) {
        if (batch.copies.isVisible(copy)) {
            copiesOfRecords[copyRecords[copy]] = copy;
        }
    }

    for (std::uint32_t taken = 0; taken < getDrawnCopies(draw, instances); ++taken) {
        const std::uint32_t record = draw.range.listed ? view.stream.runPlaces[first + taken] : first + taken;
        const std::uint32_t copy = copiesOfRecords[record];
        const math::Mat4& transform = batch.copies.transforms[copy];
        const float shown = batch.copies.tints.empty() || !fades ? alpha : alpha * batch.copies.tints[copy].a;
        const math::Sphere3D bounds = RenderWorld3D::placeBounds(sphere, instances.transforms[place] * transform);
        if (shown < job.minAlpha || (culled && frustum.classify(bounds) == math::Frustum3D::Containment::Outside)) {
            continue;
        }

        for (Draw single : draws) {
            single.range = {.first = record, .count = 1};
            single.firstShell += taken * single.shells;
            view.pickDraws.push_back(single);
            job.surfaces.push_back({.instance = surface.instance, .copy = copy, .submesh = surface.submesh});
        }
    }
}

// A pick whose pipelines still compile draws again in the next frame and keeps its waits from the views of the app. The surfaces of the overlays draw in a pass of their own over the others, with a depth of their own, and the read of the texels answers in a later frame.
void Renderer3D::State::renderPick(View& view) {
    PickJob& job = *std::ranges::find(picks, view.capture, &PickJob::number);
    const std::size_t waited = stats.waitingDraws;
    try {
        for (const Draw& draw : view.pickDraws) {
            static_cast<void>(waitsForPipeline(getMaskPipeline(view, draw, {.texel = MaskInk::Texel::Number}, 1)));
        }
    } catch (const std::invalid_argument& error) {
        job.error = error.what();
        job.step = PickStep::Ended;
    }

    const bool waits = stats.waitingDraws > waited;
    stats.waitingDraws = waited;
    if (waits || job.step == PickStep::Ended) {
        return;
    }

    if (!job.texels.isValid()) {
        job.texels = device.createRenderTarget(2, 1, {}, {.announcesLoss = false});
    }

    if (!pickSceneCleared) {
        const gpu::Device::DepthStencilAttachment scene{.image = pickScene.get(), .depthLoad = gpu::Device::Load::Clear, .depthStore = gpu::Device::Store::Store, .clearDepth = depth.reversedDepth ? 0.0F : 1.0F};
        composer.beginPass({.depthStencil = scene, .label = "haylen-pick3d-scene"});
        composer.endPass();
        ++stats.passes;
        pickSceneCleared = true;
    }

    MaskView mask = makeMaskView(view, false);
    mask.depth = pickScene.get();
    const std::span<const Draw> draws = view.pickDraws;
    const auto overlay = std::ranges::find(draws, Queue::Overlay, [](const Draw& draw) { return getDrawQueue(draw); });
    const auto split = static_cast<std::size_t>(overlay - draws.begin());
    drawPickPass(view, job, mask, draws.first(split), 0, true);
    if (split < draws.size()) {
        drawPickPass(view, job, mask, draws.subspan(split), split, false);
    }

    job.step = PickStep::Reading;
    // clang-format off
    device.readTargetLight(job.texels, [this, number = job.number](std::optional<graphics::Device::TargetLight> texels, const std::string& error) {
        answerPick(number, texels, error);
    }, reading.getLifetime());
    // clang-format on
}

// The surfaces draw twice, their numbers into the first texel and their distances into the second, each through the projection of the one pixel.
void Renderer3D::State::drawPickPass(const View& view, const PickJob& job, const MaskView& mask, std::span<const Draw> draws, std::size_t first, bool clears) {
    gpu::Device& gpu = device.getGpu();
    const gpu::Device::ColorAttachment color{.image = job.texels.getTexture().getResource()->getImage(), .load = clears ? gpu::Device::Load::Clear : gpu::Device::Load::Keep, .clear = math::Color::transparent()};
    const gpu::Device::DepthStencilAttachment depthAttachment{.image = pickDepth.get(), .depthLoad = gpu::Device::Load::Clear, .depthStore = gpu::Device::Store::Discard, .clearDepth = depth.reversedDepth ? 0.0F : 1.0F};
    composer.beginPass({.colors = std::span(&color, 1), .depthStencil = depthAttachment, .label = "haylen-pick3d-pass"});
    ++stats.passes;
    for (const MaskInk::Texel texel : {MaskInk::Texel::Number, MaskInk::Texel::Distance}) {
        const math::Rect2D place{texel == MaskInk::Texel::Number ? 0.0F : 1.0F, 0.0F, 1.0F, 1.0F};
        gpu.applyViewport(place);
        gpu.applyScissor(place);
        Applied applied;
        for (std::size_t index = 0; index < draws.size(); ++index) {
            drawMaskSurface(view, mask, draws[index], {.value = static_cast<float>(first + index + 1), .minAlpha = job.minAlpha, .texel = texel}, 1, applied);
        }
    }

    composer.endPass();
}

// The four bytes of a texel, from its lowest channel.
std::uint32_t Renderer3D::State::readPickTexel(const graphics::Device::TargetLight& texels, std::size_t texel) noexcept {
    std::uint32_t value = 0;
    for (std::size_t channel = 0; channel < 4; ++channel) {
        value |= static_cast<std::uint32_t>(std::lround(texels.values[texel * 4 + channel] * 255.0F)) << (channel * 8);
    }

    return value;
}

// The distance along the camera gives the distance along the ray, whose origin lies on the near plane. An instance that left the world since the frame of the pick answers as nothing does.
void Renderer3D::State::answerPick(std::uint64_t number, const std::optional<graphics::Device::TargetLight>& texels, const std::string& error) {
    const auto found = std::ranges::find(picks, number, &PickJob::number);
    if (found == picks.end()) {
        return;
    }

    PickJob job = std::move(*found);
    picks.erase(found);
    followOrigin(job);
    if (!texels) {
        job.done(std::nullopt, error);
        return;
    }

    const std::uint32_t surface = readPickTexel(*texels, 0);
    if (surface == 0 || surface > job.surfaces.size() || !job.world->contains(job.surfaces[surface - 1].instance)) {
        job.done(std::nullopt, {});
        return;
    }

    const math::Vec3 forward = job.camera.getForward();
    const auto depthAlong = std::bit_cast<float>(readPickTexel(*texels, 1));
    const float distance = (depthAlong - math::Vec3::dot(job.ray.origin - job.camera.position, forward)) / math::Vec3::dot(job.ray.direction, forward);
    const PickedSurface& picked = job.surfaces[surface - 1];
    job.done(Pick{.instance = picked.instance, .copy = picked.copy, .submesh = picked.submesh, .point = job.ray.at(distance), .distance = distance}, {});
}

// A capture, a sky, a preparation or a pick whose owner ended leaves without a word, a sky draws in the frame after it was asked for, and a capture or a sky that cannot draw its step, such as one whose camera names an effect that left since, ends with the sentence that says why.
void Renderer3D::drawCaptures(bool appShown) {
    State& current = *state;
    if (!current.drawing) {
        throw std::logic_error("The captures of 3D views draw only while the frame draws.");
    }

    current.appShown = appShown;

    std::erase_if(current.captures, [](const State::CaptureJob& job) { return job.owner.isEnded(); });
    std::erase_if(current.skies, [](const State::SkyJob& job) { return job.owner.isEnded(); });
    std::erase_if(current.preparations, [](const State::PreparationJob& job) { return job.owner.isEnded(); });
    std::erase_if(current.picks, [](const State::PickJob& job) { return job.owner.isEnded(); });
    current.finishQualityChange();
    current.lightmapBakes.collect();
    current.lightmapBakes.deliver();
    const bool captures = isCapturing() || isCapturingProbes() || isBakingImpostors() || isBakingLightmaps();
    if (!captures || current.waitsForShaders()) {
        return;
    }

    current.drawNextSky(*this);
    current.drawNextCapture(*this);
    current.drawPreparations(*this);
    current.drawPicks(*this);

    // The faces of probes and the views of impostors keep nothing between frames, so they take the slots after every other view and move none of them.
    current.drawProbes(*this, !appShown);
    current.drawImpostors(*this);
}

void Renderer3D::State::drawNextSky(graphics::FrameSource& source) {
    if (skies.empty()) {
        return;
    }

    SkyJob sky = std::move(skies.front());
    skies.erase(skies.begin());
    try {
        drawSky(sky, source);
    } catch (const std::invalid_argument& error) {
        sky.done(error.what());
        return;
    }

    sky.done({});
}

void Renderer3D::State::drawNextCapture(graphics::FrameSource& source) {
    if (captures.empty()) {
        return;
    }

    try {
        drawCapture(captures.front(), source);
    } catch (const std::invalid_argument& error) {
        const CaptureCallback done = std::move(captures.front().done);
        captures.erase(captures.begin());
        done(std::nullopt, error.what());
    }
}

bool Renderer3D::isCapturing() const noexcept {
    return !state->captures.empty() || !state->skies.empty() || !state->preparations.empty() || !state->picks.empty();
}

bool Renderer3D::isReadingShaders() const noexcept {
    return state->waitedForShaders;
}

bool Renderer3D::isCompilingPipelines() const noexcept {
    return state->stats.waitingDraws > 0;
}

bool Renderer3D::isBakingEnvironments() const noexcept {
    return state->environments.isWaiting(state->frame);
}

void Renderer3D::advanceProbes(double seconds) noexcept {
    state->reflectionProbes.advance(seconds);
    state->lightProbeGrids.advance(seconds);
}

bool Renderer3D::isCapturingProbes() const noexcept {
    return state->reflectionProbes.isCapturing() || state->lightProbeGrids.isCapturing();
}

bool Renderer3D::isBakingImpostors() const noexcept {
    return state->impostors.isBaking();
}

bool Renderer3D::isBakingLightmaps() const noexcept {
    return state->lightmapBakes.isBaking();
}

bool Renderer3D::isAwaitingProbes() const noexcept {
    return state->reflectionProbes.isWaiting() || state->lightProbeGrids.isWaiting();
}

void Renderer3D::addAnchor(const std::shared_ptr<Anchor3D>& anchor) {
    if (!anchor) {
        throw std::invalid_argument("The 3D renderer needs an anchor to measure.");
    }

    state->anchors.add(anchor);
    state->shaders.preload();
}

void Renderer3D::removeAnchor(const Anchor3D& anchor) {
    state->anchors.remove(anchor);
}

bool Renderer3D::hasAnchor(const Anchor3D& anchor) const noexcept {
    return state->anchors.contains(anchor);
}

void Renderer3D::render(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, const ViewOptions& options) {
    requireRunning();
    State& current = *state;
    if (!current.drawing) {
        throw std::logic_error("A 3D view draws only while the frame draws, such as in the render hook of a scene.");
    }

    if (!world) {
        throw std::invalid_argument("A 3D view needs a render world to draw.");
    }

    const math::Rect2D destination = current.getDestination(current.composer.getCurrentDestination());
    const std::optional<State::Placement> placed = current.placeView(camera, destination);
    if (!placed || current.waitsForShaders()) {
        return;
    }

    const auto [area, size, format, samples] = *placed;
    if (current.composer.getCurrentDestination() == 0) {
        noteActiveView(world, camera, size);
    }

    if (!camera.stereo) {
        const bool onScreen = current.composer.getCurrentDestination() == 0;
        const std::uint32_t number = options.feedsWorld ? 0U : ++current.numberedViews;
        if (!options.feedsWorld) {
            const math::Rect2D shown = onScreen ? current.composer.getViewport().getVisibleRect() : destination;
            world->precedeParts(*this, {.world = world, .camera = camera, .destination = shown, .pixels = size, .viewer = camera.position, .screenOrder = onScreen ? std::optional(options.order) : std::nullopt, .number = number});
        }

        const math::Mat4 projection = camera.getProjectionMatrix(size, current.depth.depthRange, current.depth.reversedDepth);
        const State::Sight sight{
            .camera = &camera,
            .position = camera.position,
            .width = static_cast<int>(size.x),
            .height = static_cast<int>(size.y),
            .viewMatrix = camera.getViewMatrix(),
            .projection = projection,
            .area = area,
            .order = options.order,
            .number = number,
            .feedsWorld = options.feedsWorld,
            .without = State::getWithout(options),
        };
        current.composer.addEntry(*this, current.addView(world, sight, destination, samples, format), options.order);
        if (onScreen) {
            current.offerPicks(*world, camera, options.order);
        }

        return;
    }

    const Camera3D::Stereo& stereo = *camera.stereo;
    const Camera3D::Eye firstEye = stereo.swapEyes ? Camera3D::Eye::Right : Camera3D::Eye::Left;
    const Camera3D::Eye secondEye = stereo.swapEyes ? Camera3D::Eye::Left : Camera3D::Eye::Right;
    State::Sight first = State::seeEye(camera, firstEye, area, size, current.depth);
    State::Sight second = State::seeEye(camera, secondEye, area, size, current.depth);
    first.feedsWorld = options.feedsWorld;
    first.without = State::getWithout(options);
    second.feedsWorld = first.feedsWorld;
    second.without = first.without;
    switch (stereo.layout) {
    case Camera3D::StereoLayout::SideBySide:
        first.area.width = std::round(area.width * 0.5F);
        second.area = {first.area.getRight(), area.y, std::max(1.0F, area.width - first.area.width), area.height};
        first.width = static_cast<int>(first.area.width);
        second.width = static_cast<int>(second.area.width);
        break;
    case Camera3D::StereoLayout::TopAndBottom:
        first.area.height = std::round(area.height * 0.5F);
        second.area = {area.x, first.area.getBottom(), area.width, std::max(1.0F, area.height - first.area.height)};
        first.height = static_cast<int>(first.area.height);
        second.height = static_cast<int>(second.area.height);
        break;
    case Camera3D::StereoLayout::Anaglyph:
        first.channels = static_cast<gpu::Device::ColorMask>(static_cast<std::uint8_t>(gpu::Device::ColorMask::Red) | static_cast<std::uint8_t>(gpu::Device::ColorMask::Alpha));
        second.channels = static_cast<gpu::Device::ColorMask>(static_cast<std::uint8_t>(gpu::Device::ColorMask::Green) | static_cast<std::uint8_t>(gpu::Device::ColorMask::Blue));
        break;
    case Camera3D::StereoLayout::ParallaxBarrier:
    case Camera3D::StereoLayout::InterlacedLines:
        first.lines = stereo.layout == Camera3D::StereoLayout::ParallaxBarrier ? State::Lines::Columns : State::Lines::Rows;
        second.lines = first.lines;
        second.parity = 1;
        break;
    case Camera3D::StereoLayout::Lenses:
        current.drawLenses(*this, world, camera, *placed, destination, options);
        return;
    }

    current.composer.addEntry(*this, current.addView(world, first, destination, samples, format), options.order);
    current.composer.addEntry(*this, current.addView(world, second, destination, samples, format), options.order);
}

void Renderer3D::render(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera) {
    render(std::move(world), camera, ViewOptions{});
}

// Every cell takes the light of the world, so a change of it reaches all of them. An environment whose first bake still works out its light, or whose bake follows a sky that moves, keeps the cells drawing, which bakes it.
void Renderer3D::findChangedCells(const RenderWorld3D& world, ViewCells3D& cells) {
    requireRunning();
    State& current = *state;
    std::uint64_t light = State::fold(State::fold(world.getLightsVersion(), current.qualityVersion), std::bit_cast<std::uint32_t>(current.pixelsPerPoint));
    bool moves = false;
    if (const std::optional<lighting3d::Environment3D>& environment = world.getEnvironment()) {
        const std::optional<EnvironmentBaker3D::Bake> bake = current.environments.request(*environment, SkySight3D::find(world, environment->getOptions(), {}, world.getEnvironmentRotation()), current.frame);
        light = State::fold(State::fold(State::fold(light, environment->getId()), environment->getVersion()), bake ? bake->revision : 0U);
        light = State::fold(light, bake && bake->ambient ? 1U : 0U);
        const bool settles = bake ? !bake->ambient || bake->follows || bake->pending : EnvironmentBaker3D::canBake(current.device.getGpu().getCapabilities());
        moves = settles || (CloudLayers3D::isMoving(environment->getOptions()) && world.getTimeScale() > 0.0F);
        if (bake) {
            light = State::fold(light, std::bit_cast<std::uint32_t>(bake->light));
            for (const std::array<float, 4>& harmonic : bake->irradiance) {
                for (const float value : harmonic) {
                    light = State::fold(light, std::bit_cast<std::uint32_t>(value));
                }
            }
        }

        for (const float value : {world.getEnvironmentRotation().x, world.getEnvironmentRotation().y, world.getEnvironmentRotation().z, world.getEnvironmentRotation().w}) {
            light = State::fold(light, std::bit_cast<std::uint32_t>(value));
        }
    }

    if (const std::optional<lighting3d::Fog3D>& fog = world.getFog()) {
        light = State::fold(State::fold(light, fog->getId()), fog->getVersion());
    }

    light = State::fold(light, world.getFogVolumesVersion());
    moves = moves || std::ranges::any_of(world.getFogVolumes(), [](const RenderWorld3D::FogVolume& held) { return held.volume.visible && held.volume.isMoving(); });

    for (const auto& [name, entry] : current.passes) {
        if (entry->isConnected() && !entry->isBlocked()) {
            light = State::fold(State::fold(light, entry->value.material.getId()), entry->value.material.getVersion());
        }
    }

    const std::size_t count = cells.getCapacity();
    current.cellDigests.assign(count, light);
    current.cellMoves.assign(count, moves ? 1 : 0);
    const RenderWorld3D::Instances instances = world.getInstances();
    for (std::uint32_t place = 0; place < instances.meshes.size(); ++place) {
        const std::uint32_t cell = cells.findCell(instances.slots[place]);
        if (cell != ViewCells3D::kNone && instances.visible[place] != 0 && current.foldInstance(current.cellDigests[cell], instances, place)) {
            current.cellMoves[cell] = 1;
        }
    }

    for (std::uint32_t cell = 0; cell < count; ++cell) {
        if (cells.contains(cell)) {
            cells.note(cell, current.cellDigests[cell], current.cellMoves[cell] != 0);
        }
    }
}

// A surface that reads the time or a texture that streams may show something else in every frame.
bool Renderer3D::State::foldInstance(std::uint64_t& digest, const RenderWorld3D::Instances& instances, std::uint32_t place) const {
    // clang-format off
    const auto foldFloats = [&digest](std::span<const float> values) {
        for (const float value : values) {
            digest = fold(digest, std::bit_cast<std::uint32_t>(value));
        }
    };
    // clang-format on
    const RenderWorld3D::Batch& batch = instances.batches[place];
    const math::Color& tint = instances.tints[place];
    const math::Vec4& custom = instances.customData[place];
    foldFloats(instances.transforms[place].values);
    foldFloats(std::array{tint.r, tint.g, tint.b, tint.a, custom.x, custom.y, custom.z, custom.w, instances.lodBiases[place]});
    for (const math::Vec4& attribute : instances.attributes[place]) {
        foldFloats(std::array{attribute.x, attribute.y, attribute.z, attribute.w});
    }

    const math::Vec4& baked = instances.lightMapPlaces[place];
    foldFloats(std::array{baked.x, baked.y, baked.z, baked.w});

    const std::uint64_t flags = (std::uint64_t{instances.stencils[place]} << 8U) | (instances.shadowOnly[place] != 0 ? 1U : 0U) | (instances.castsShadows[place] != 0 ? 2U : 0U) | (instances.receivesShadows[place] != 0 ? 4U : 0U);
    digest = fold(fold(fold(digest, flags), instances.layers[place]), instances.deformVersions[place]);
    digest = fold(fold(fold(digest, batch.revision), batch.shown), instances.clips->getVersion(instances.clipGroups[place]));
    bool moves = false;
    for (const Material3D& material : instances.materials[place]) {
        moves = foldSurface(digest, instances.meshes[place], material) || readsTime(material) || moves;
    }

    return moves;
}

bool Renderer3D::renderCells(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, const std::shared_ptr<ViewCells3D>& cells, const math::Rect2D& area) {
    requireRunning();
    State& current = *state;
    if (!current.drawing) {
        throw std::logic_error("The cells of a 3D view draw only while the frame draws.");
    }

    if (!world || !cells) {
        throw std::invalid_argument("The cells of a 3D view need a render world and the image that holds them.");
    }

    const bool plain = camera.effects.empty() && camera.post.effects.empty() && camera.antialiasing.empty() && !camera.autoExposure && !camera.stereo && camera.resolutionScale == 1.0F && !camera.renderHeight && !camera.dynamicResolution.value_or(false);
    if (!plain || camera.clear != Camera3D::Clear::Color) {
        throw std::invalid_argument("A camera that draws cells must clear to a color and take no effects, antialiasing by name, automatic exposure, stereo, resolution scale, render height or a scale that the adaptive quality picks, since those mix the pixels of cells next to each other.");
    }

    if (current.waitsForShaders()) {
        current.waitingCells.push_back(cells);
        return false;
    }

    const std::optional<State::Placement> placed = current.placeView(camera, area);
    if (!placed) {
        return false;
    }

    const State::Sight sight{
        .camera = &camera,
        .position = camera.position,
        .width = static_cast<int>(placed->size.x),
        .height = static_cast<int>(placed->size.y),
        .viewMatrix = camera.getViewMatrix(),
        .projection = camera.getProjectionMatrix(placed->size, current.depth.depthRange, current.depth.reversedDepth),
        .area = placed->area,
        .feedsWorld = true,
        .cells = cells,
    };
    static_cast<void>(current.addView(world, sight, area, placed->samples, placed->format));
    return true;
}

// A transition reaches the destination as an entry of its own, which renders no pass of its own before the destination draws. Its images take a depth that the device samples, which the 3D graphics plugin asks for where the device has it.
void Renderer3D::drawTransition(const Transition& transition) {
    State& current = *state;
    if (!current.drawing) {
        throw std::logic_error("A scene transition of 3D draws only while the frame draws, such as in the render hook of a scene.");
    }

    if (!transition.frames.outgoing.getDepthTexture().isValid() || !transition.frames.incoming.getDepthTexture().isValid()) {
        throw std::invalid_argument("The scene transitions of 3D read how far the surfaces of the scenes lie, and this device samples no depth image of the format of 3D views. Use a transition of 2D, such as \"crossFade\", on this device.");
    }

    if (current.waitsForShaders()) {
        return;
    }

    current.transitions.push_back({.transition = transition, .area = current.getDestination(current.composer.getCurrentDestination())});
    current.composer.addEntry(*this, State::kTransitionEntry + current.transitions.size() - 1, 0);
}

void Renderer3D::renderGroup(std::shared_ptr<RenderWorld3D> world, const Camera3D& group, std::span<const Camera3D* const> subcameras, const ViewOptions& options) {
    addGroup(world, group, subcameras, options);
}

// Every subcamera is checked before the first one draws, so a group that cannot draw adds no view, and the first subcamera that shows in the destination leads the others.
std::optional<std::size_t> Renderer3D::addGroup(const std::shared_ptr<RenderWorld3D>& world, const Camera3D& group, std::span<const Camera3D* const> subcameras, const ViewOptions& options) {
    requireRunning();
    State& current = *state;
    if (!current.drawing) {
        throw std::logic_error("A 3D view draws only while the frame draws, such as in the render hook of a scene.");
    }

    if (!world) {
        throw std::invalid_argument("A 3D view needs a render world to draw.");
    }

    if (subcameras.empty() || subcameras.size() > kMaxSubcameras) {
        throw std::invalid_argument(std::format("A group camera draws from 1 to {} subcameras.", kMaxSubcameras));
    }

    if (group.stereo) {
        throw std::invalid_argument("A group camera sees for its subcameras through one sight, so it takes no stereo. Give each eye a subcamera of its own.");
    }

    ClipPlanes3D::check(group.clipPlanes);

    const math::Rect2D destination = current.getDestination(current.composer.getCurrentDestination());
    const math::Rect2D groupArea = group.getViewArea(destination);
    const math::Vec2 groupSize{std::max(1.0F, std::round(groupArea.width)), std::max(1.0F, std::round(groupArea.height))};
    const math::Mat4 groupProjection = group.getProjectionMatrix(groupSize, current.depth.depthRange, current.depth.reversedDepth);
    std::array<std::optional<State::Placement>, kMaxSubcameras> placements{};
    math::Vec3 viewer{};
    for (std::size_t index = 0; index < subcameras.size(); ++index) {
        const Camera3D* subcamera = subcameras[index];
        if (subcamera == nullptr) {
            throw std::invalid_argument("Every subcamera of a group camera must be a camera.");
        }

        if (subcamera->stereo) {
            throw std::invalid_argument("A subcamera of a group camera draws one view, so it takes no stereo. Give each eye a subcamera of its own.");
        }

        placements[index] = current.placeView(*subcamera, destination);
        viewer = viewer + subcamera->position / static_cast<float>(subcameras.size());
    }

    if (current.waitsForShaders()) {
        return std::nullopt;
    }

    std::optional<std::size_t> leader;
    for (std::size_t index = 0; index < subcameras.size(); ++index) {
        if (!placements[index]) {
            continue;
        }

        const Camera3D& subcamera = *subcameras[index];
        const State::Placement& placed = *placements[index];
        const math::Mat4 projection = subcamera.getProjectionMatrix(placed.size, current.depth.depthRange, current.depth.reversedDepth);
        const State::Sight sight{.camera = &subcamera, .position = subcamera.position, .width = static_cast<int>(placed.size.x), .height = static_cast<int>(placed.size.y), .viewMatrix = subcamera.getViewMatrix(), .projection = projection, .area = placed.area, .order = options.order, .viewer = viewer, .feedsWorld = options.feedsWorld, .without = State::getWithout(options), .group = &group, .groupProjection = groupProjection, .leader = leader};
        const std::size_t view = current.addView(world, sight, destination, placed.samples, placed.format);
        current.composer.addEntry(*this, view, options.order);
        leader = leader.value_or(view);
    }

    return leader;
}

// The second eye follows what the first eye culled, the lights it chose and the shadows planned for it, as a view of its group, while its own camera lights its surfaces from its eye.
void Renderer3D::State::pairEyes(std::size_t first, std::size_t second) {
    views[first].partner = second;
    views[second].partner = first;
    views[second].leader = first;
    eyePairs.emplace_back(first, second);
}

void Renderer3D::pairEyes(std::size_t first, std::size_t second) {
    state->pairEyes(first, second);
}

void Renderer3D::renderGroup(std::shared_ptr<RenderWorld3D> world, const Camera3D& group, std::span<const Camera3D* const> subcameras) {
    renderGroup(std::move(world), group, subcameras, ViewOptions{});
}

void Renderer3D::renderSession(std::shared_ptr<RenderWorld3D> world, const xr::Session& session, const Camera3D& camera, const SessionOptions& options) {
    requireRunning();
    State& current = *state;
    if (!current.drawing) {
        throw std::logic_error("A 3D view draws only while the frame draws, such as in the render hook of a scene.");
    }

    current.sessions.render(*this, world, session, camera, options, current.frame);
}

void Renderer3D::renderSession(std::shared_ptr<RenderWorld3D> world, const xr::Session& session, const Camera3D& camera) {
    renderSession(std::move(world), session, camera, SessionOptions{});
}

core::Connection Renderer3D::addEffect(std::string name, std::shared_ptr<ViewEffect3D> effect, core::Lifetime owner) {
    requireRunning();
    if (name.empty()) {
        throw std::invalid_argument("An effect of 3D views needs a name.");
    }

    if (!effect) {
        throw std::invalid_argument(std::format("The effect of 3D views \"{}\" needs an effect to run.", name));
    }

    return State::connect<std::shared_ptr<ViewEffect3D>>(state->effects, std::move(name), std::move(effect), std::move(owner), "effect");
}

core::Connection Renderer3D::addAntialiasing(std::string name, std::shared_ptr<Antialiasing3D> antialiasing, core::Lifetime owner) {
    requireRunning();
    if (name.empty()) {
        throw std::invalid_argument("An antialiasing of 3D views needs a name.");
    }

    if (!antialiasing) {
        throw std::invalid_argument(std::format("The antialiasing of 3D views \"{}\" needs a method to run.", name));
    }

    return State::connect<std::shared_ptr<Antialiasing3D>>(state->antialiasings, std::move(name), std::move(antialiasing), std::move(owner), "antialiasing");
}

core::Connection Renderer3D::addPostEffect(std::string name, std::shared_ptr<PostEffect3D> effect, core::Lifetime owner) {
    requireRunning();
    if (name.empty()) {
        throw std::invalid_argument("An effect of the lens of 3D views needs a name.");
    }

    if (!effect) {
        throw std::invalid_argument(std::format("The effect of the lens of 3D views \"{}\" needs an effect to run.", name));
    }

    return State::connect<std::shared_ptr<PostEffect3D>>(state->postEffects, std::move(name), std::move(effect), std::move(owner), "effect of the lens");
}

std::shared_ptr<PostEffect3D> Renderer3D::findPostEffect(std::string_view name) const {
    const auto found = state->postEffects.find(name);
    if (found == state->postEffects.end() || !found->second->isConnected()) {
        return nullptr;
    }

    return found->second->value;
}

// A tone mapping holds the thirty-two programs of the output of a view, which every source of `haylen/3d/output3d.glsl` compiles into, and an app that leaves out `stereoViews` carries only the sixteen of them that show no layer of a pair of eyes.
core::Connection Renderer3D::addToneMapping(std::string name, graphics::Shader shader, core::Lifetime owner) {
    requireRunning();
    if (name.empty()) {
        throw std::invalid_argument("A tone mapping of 3D views needs a name.");
    }

    const std::vector<std::string> programs = shader.isValid() ? shader.getSourcePrograms() : std::vector<std::string>();
    const bool stereo = state->shaders.getFeatures().has("stereoViews");
    std::array<std::string_view, State::kOutputFeatures.size()> features{};
    for (unsigned variant = 0; variant < State::kOutputVariants; ++variant) {
        if (!stereo && (variant & State::kLayerOutput) != 0) {
            continue;
        }

        if (programs.size() != 1 || !shader.findVariant(programs.front(), State::getOutputFeatures(variant, features))) {
            throw std::invalid_argument(std::format("The shader of the tone mapping of 3D views \"{}\" holds no variant of one program with the features of a color table, an automatic exposure, added light, a layer of a pair of eyes and the light of surfaces without tone mapping. Compile a source that includes \"haylen/3d/output3d.glsl\", which makes the thirty-two variants of a tone mapping.", name));
        }
    }

    shader.prepare(state->device);
    return State::connect<graphics::Shader>(state->toneMappings, std::move(name), std::move(shader), std::move(owner), "tone mapping");
}

const DepthConvention3D& Renderer3D::getDepthConvention() const noexcept {
    return state->depth;
}

gpu::Device::PixelFormat Renderer3D::getColorFormat() const noexcept {
    return state->deviceSupport.getColorFormat();
}

gpu::Device::PixelFormat Renderer3D::getDepthFormat() const noexcept {
    return state->deviceSupport.getDepthFormat();
}

Tier3D Renderer3D::getTier() const noexcept {
    return state->deviceSupport.getTier();
}

Capabilities3D Renderer3D::getCapabilities() const {
    Capabilities3D capabilities;
    capabilities.tier = getTier();
    capabilities.features.reserve(DeviceSupport3D::kFeatures.size());
    for (const Degradation3D::Kind kind : DeviceSupport3D::kFeatures) {
        capabilities.features.push_back({.kind = kind, .support = state->deviceSupport.getSupport(kind)});
    }

    for (const auto& [name, entry] : state->effects) {
        if (entry->isConnected()) {
            capabilities.effects.push_back({.name = name, .support = state->measureEffect(*entry->value)});
        }
    }

    for (const auto& [name, entry] : state->postEffects) {
        if (entry->isConnected()) {
            capabilities.postEffects.push_back({.name = name, .support = state->measurePostEffect(*entry->value)});
        }
    }

    for (const auto& [name, entry] : state->antialiasings) {
        if (entry->isConnected()) {
            capabilities.antialiasings.push_back({.name = name, .support = state->measureAntialiasing(*entry->value)});
        }
    }

    return capabilities;
}

int Renderer3D::getDefaultSamples() const noexcept {
    return state->deviceSupport.getDefaultSamples(state->deviceSupport.getColorFormat());
}

void Renderer3D::setPicking(debug::Picking* value) noexcept {
    state->picking = value;
}

bool Renderer3D::isPicking() const noexcept {
    return state->picking != nullptr && state->picking->isActive();
}

bool Renderer3D::isPickSearching() const noexcept {
    return state->picking != nullptr && state->picking->isSearching();
}

debug::Picking::Tag Renderer3D::getPickTag(const RenderWorld3D& world, MeshInstance3D instance) noexcept {
    return {.owner = debug::Picking::ownerOf(&world), .item = (static_cast<std::uint64_t>(instance.generation) << 32U) | instance.slot};
}

MeshInstance3D Renderer3D::getPickInstance(const debug::Picking::Tag& tag) noexcept {
    return {.slot = static_cast<std::uint32_t>(tag.item & 0xFFFFFFFFU), .generation = static_cast<std::uint32_t>(tag.item >> 32U)};
}

core::Connection Renderer3D::addPass(std::string name, PassOptions options, core::Lifetime owner) {
    requireRunning();
    if (name.empty()) {
        throw std::invalid_argument("A pass of 3D views needs a name.");
    }

    if (!options.material.isValid()) {
        throw std::invalid_argument(std::format("The pass of 3D views \"{}\" needs a material to draw with.", name));
    }

    if (options.layers == 0) {
        throw std::invalid_argument(std::format("The pass of 3D views \"{}\" needs at least one layer of the mesh instances it draws.", name));
    }

    if (std::ranges::any_of(options.tags, [](const std::string& tag) { return tag.empty(); })) {
        throw std::invalid_argument(std::format("A tag of the pass of 3D views \"{}\" must hold a name, such as \"water\".", name));
    }

    return State::connect<PassOptions>(state->passes, std::move(name), std::move(options), std::move(owner), "pass");
}

core::Connection Renderer3D::addPickSource(std::string name, const PickSource& source, core::Lifetime owner) {
    requireRunning();
    if (name.empty()) {
        throw std::invalid_argument("A source of the picks of 3D views needs a name.");
    }

    return State::connect<const PickSource*>(state->pickSources, std::move(name), &source, std::move(owner), "source of picks");
}

// A view looks for the hit of a pick along the ray through its point, and the selected instance offers its placement in every view of its world.
void Renderer3D::State::offerPicks(const RenderWorld3D& world, const Camera3D& camera, int order) {
    if (picking == nullptr || !picking->isActive()) {
        return;
    }

    const graphics::GizmoView view = Gizmo3D::getView(camera, composer.getViewport().getVisibleRect());
    const debug::Picking::Depth rank{.canvasOrder = order};
    const std::optional<math::Vec2>& point = picking->getSearchPoint();
    if (point && view.getArea().contains(*point)) {
        const std::optional<RenderWorld3D::Hit> hit = world.raycast(view.getRay(*point), {});
        if (hit) {
            offerPick(world, hit->instance, view, rank, hit->distance);
        }
    }

    const std::optional<debug::Picking::Tag>& selected = picking->getSelected();
    if (!selected || selected->owner != debug::Picking::ownerOf(&world)) {
        return;
    }

    const MeshInstance3D instance = getPickInstance(*selected);
    if (world.contains(instance)) {
        offerPick(world, instance, view, rank, std::nullopt);
    }
}

// A source of picks that moves the instance places it, and any other instance takes its matrix in the world, which only an affine matrix that keeps every axis splits into the parts that the gizmo moves.
void Renderer3D::State::offerPick(const RenderWorld3D& world, MeshInstance3D instance, const graphics::GizmoView& view, const debug::Picking::Depth& rank, std::optional<float> distance) {
    debug::Picking::Placement3D placement{.bounds = world.getMesh(instance).getBox(), .viewProjection = view.getViewProjection(), .area = view.getArea()};
    const bool placed = std::ranges::any_of(pickSources, [&](const auto& entry) { return entry.second->isConnected() && entry.second->value->place(world, instance, placement); });
    if (!placed) {
        const math::Mat4& matrix = world.getTransform(instance);
        if (matrix.getRow(3) != math::Vec4{0.0F, 0.0F, 0.0F, 1.0F} || !matrix.isInvertible()) {
            return;
        }

        placement.transform = math::Transform3D::fromMatrix(matrix);
    }

    picking->offer(getPickTag(world, instance), placement, rank, distance);
}

const Renderer3D::ActiveView* Renderer3D::findActiveView(const RenderWorld3D& world) const noexcept {
    const auto found = std::ranges::find_if(state->activeViews, [&world](const std::pair<std::weak_ptr<const RenderWorld3D>, ActiveView>& view) { return view.first.lock().get() == &world; });
    return found != state->activeViews.end() ? &found->second : nullptr;
}

void Renderer3D::noteActiveView(const std::shared_ptr<RenderWorld3D>& world, const Camera3D& camera, math::Vec2 size) {
    if (findActiveView(*world) != nullptr) {
        return;
    }

    const math::Mat4 projection = camera.getProjectionMatrix(size, state->depth.depthRange, state->depth.reversedDepth);
    const math::Vec2 reach{1.0F / std::fabs(projection.values[0]), 1.0F / std::fabs(projection.values[5])};
    const bool orthographic = camera.projection == Camera3D::Projection::Orthographic;
    state->activeViews.emplace_back(world, ActiveView{.position = camera.position, .rotation = camera.getOrientation(), .orthographic = orthographic, .reach = reach, .nearPlane = camera.nearPlane, .farPlane = camera.farPlane});
}

const Renderer3D::Stats& Renderer3D::getStats() const noexcept {
    return state->stats;
}

std::span<const Degradation3D> Renderer3D::getDegradations() const noexcept {
    return state->degradations.getEntries();
}

Renderer3D::Memory Renderer3D::readMemory() {
    // clang-format off
    const auto bytesOf = [](std::string_view name) {
        const std::optional<debug::ObjectCounter::Snapshot> found = debug::ObjectCounter::find(name);
        return found ? static_cast<std::size_t>(found->bytes) : std::size_t{0};
    };
    // clang-format on
    return {.textures = bytesOf("Texture"), .targets = bytesOf("RenderTarget"), .meshes = bytesOf("Mesh3D") + bytesOf("MeshPool3D")};
}

void Renderer3D::reportStats(debug::Counters& counters) const {
    const Stats& stats = state->stats;
    counters.add("views3D", "3D views", stats.views);
    counters.add("stillViews3D", "3D views held still", stats.stillViews);
    counters.add("settledViews3D", "3D views settled", stats.settledViews);
    counters.add("passes", "Passes", stats.passes);
    counters.add("drawCalls", "Draw calls", stats.drawCalls);
    counters.add("triangles3D", "3D triangles", stats.triangles);
    counters.add("effects3D", "3D view effects", stats.effects);
    counters.add("instances3D", "3D instances", stats.instances);
    counters.add("culled3D", "3D instances culled", stats.culled);
    counters.add("distanceCulled3D", "3D instances past their draw distance", stats.distanceCulled);
    counters.add("occlusionCulled3D", "3D instances hidden by occluders", stats.occlusionCulled);
    counters.add("testedCopies3D", "3D copies tested on the GPU", stats.testedCopies);
    counters.add("lodDraws3D", "3D instances at a coarser level", stats.lodDraws);
    counters.add("lights3D", "3D lights", stats.lights);
    counters.add("lightsCut3D", "3D lights cut", stats.lightsCut);
    counters.add("decals3D", "3D decals", stats.decals);
    counters.add("decalsCut3D", "3D decals cut", stats.decalsCut);
    counters.add("reflectionProbes3D", "3D reflection probes", stats.reflectionProbes);
    counters.add("reflectionProbesCut3D", "3D reflection probes cut", stats.reflectionProbesCut);
    counters.add("reflectionProbeFaces3D", "3D reflection probe faces drawn", stats.reflectionProbeFaces);
    counters.add("lightProbeGrids3D", "3D light probe grids", stats.lightProbeGrids);
    counters.add("lightProbeGridsCut3D", "3D light probe grids cut", stats.lightProbeGridsCut);
    counters.add("lightProbeFaces3D", "3D light probe faces drawn", stats.lightProbeFaces);
    counters.add("lightProbeRays3D", "3D light probe rays", stats.lightProbeRays);
    counters.add("fogVolumes3D", "3D fog volumes", stats.fogVolumes);
    counters.add("fogVolumesCut3D", "3D fog volumes cut", stats.fogVolumesCut);
    counters.add("shadowCasters3D", "3D shadow casters", stats.shadowCasters);
    counters.add("shadowTiles3D", "3D shadow tiles drawn", stats.shadowTiles);
    counters.add("shadowTilesCached3D", "3D shadow tiles kept", stats.shadowTilesCached);
    counters.add("pipelineChanges3D", "3D pipeline changes", stats.pipelineChanges);
    counters.add("waitingDraws3D", "3D draws waiting for their pipelines", stats.waitingDraws);
    counters.add("uploadedBytes", "Uploaded bytes", stats.uploadedBytes);
    counters.add("stereoViews3D", "3D views of two eyes in one pass", stats.stereoViews);
    counters.add("degraded3D", "3D features drawn with less", state->degradations.getEntries().size());
}

void Renderer3D::beginFrame(graphics::FrameComposer&) {
    state->drawing = true;
    state->waitedForShaders = false;
    state->localDrawn = false;
    state->localShadowsWait = false;
    state->preparedShadowsWait = false;
    state->forgetParameters();
    state->stats = {};
    state->degradations.begin();
    state->activeViews.clear();
    ++state->frame;
    state->environments.endFrame(state->frame);
    state->decalAtlas.endFrame(state->frame);
    state->probeTiles.beginFrame(state->frame);
    state->reflectionProbes.beginFrame(state->frame);
    state->lightProbeGrids.beginFrame(state->frame);
    state->impostors.collect();
    state->lightmapBakes.collect();
    state->substitutes.collect(state->frame);
    state->meshEdges.collect(state->frame);
}

void Renderer3D::closeEntry() {}

// The images of the views and the buffers of their worlds are claimed on the frame thread, and the views cull and sort their draws in parallel, since each one writes only its own list.
void Renderer3D::prepare(graphics::FrameComposer&) {
    State& current = *state;
    current.drawing = false;
    current.capQuads.clear();

    // The parts of the worlds place their instances first, which may make meshes and write textures that the frame uploads next.
    for (std::size_t index = 0; index < current.viewCount; ++index) {
        current.views[index].world->prepareParts();
    }

    // The portable tier culls the copies of every large batch by their blocks, as the compute programs of the modern one cull them one by one.
    const std::size_t fewest = current.deviceSupport.getTier() == Tier3D::Modern ? std::numeric_limits<std::size_t>::max() : InstanceCulling3D::kMinCopies;
    for (std::size_t index = 0; index < current.viewCount; ++index) {
        current.views[index].world->prepareCopyBlocks(fewest);
    }

    for (std::size_t index = 0; index < current.viewCount; ++index) {
        current.views[index].world->updateLodGroups();
    }

    for (std::size_t index = 0; index < current.viewCount; ++index) {
        State::View& view = current.views[index];
        current.claimBuffer(view);
        current.prepareLightCulling(view);
    }

    current.resizeShadows();

    // The air dims the sun and the moon before the views take their lights.
    for (std::size_t index = 0; index < current.viewCount; ++index) {
        current.takeSky(current.views[index]);
    }

    current.takeBakeSky();
    current.chooseSceneDepths();

    // Every view draws the occluders that its own eye sees before any view culls, since the view leading a group asks them all.
    // clang-format off
    current.jobs.parallelFor(0, current.viewCount, 1, [&current](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            current.drawOccluders(current.views[index]);
        }
    });
    current.jobs.parallelFor(0, current.viewCount, 1, [&current](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            if (current.views[index].leader == index) {
                current.cull(current.views[index]);
            }
        }
    });
    current.prepareCulling();
    current.jobs.parallelFor(0, current.viewCount, 1, [&current](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            if (current.views[index].culls) {
                current.listCulling(current.views[index]);
            }
        }
    });
    // clang-format on

    for (std::size_t index = 0; index < current.viewCount; ++index) {
        if (current.views[index].leader == index) {
            current.prepareLines(current.views[index]);
            current.prepareCaps(current.views[index]);
        }
    }

    current.writeCapQuads();

    // The views of group cameras take what the views leading them culled, once those culled.
    bool follows = false;
    for (std::size_t index = 0; index < current.viewCount; ++index) {
        follows = follows || current.views[index].leader != index;
    }

    if (follows) {
        // clang-format off
        current.jobs.parallelFor(0, current.viewCount, 1, [&current](std::size_t begin, std::size_t end) {
            for (std::size_t index = begin; index < end; ++index) {
                State::View& view = current.views[index];
                if (view.leader != index) {
                    current.follow(view, current.views[view.leader]);
                }
            }
        });
        // clang-format on
    }

    // The views of the faces of probes stand in no eye of the person, so they choose no level that the others keep. Views cull in parallel and each reads the levels of detail of the frame before, so the levels they chose reach their worlds only once every view culled, in the order of the views, and the views of a group camera keep the levels of the view leading them. A view that prepares draws every level and chooses none.
    for (std::size_t index = 0; index < current.viewCount; ++index) {
        if (current.views[index].leader == index && !current.views[index].prepares && !current.views[index].picks && !current.views[index].probeFace) {
            current.keepLevels(current.views[index]);
        }
    }

    current.orderSplats();

    // The tiles of spot and point lights collect their casters at the levels that the views chose, once every view planned its lights.
    current.cacheShadows();
    current.noteUses();
    current.prepareShadowLayers();
    current.reflectionProbes.prepare();

    // The image of a view and its G-buffer follow what its draws need, such as soft surfaces and outlines, so they come after the draws of the frame are known.
    for (std::size_t index = 0; index < current.viewCount; ++index) {
        if (current.views[index].picks) {
            current.collectPicked(current.views[index]);
            continue;
        }

        current.collectOutlines(current.views[index]);
        current.collectPostMasks(current.views[index]);
        current.prepareDebug(current.views[index]);
        current.prepareReflectionEnvironments(current.views[index]);
        current.requestDecalLayers(current.views[index]);
        current.requestCookieLayers(current.views[index]);
        current.requestProbes(current.views[index]);
        current.measureSurfaces(current.views[index]);
    }

    current.lightLayers.prepare(current.probeTiles.getPageCount());
    current.degradations.add(Degradation3D::Kind::ReflectionProbeTiles, current.reflectionProbes.countReduced(), "The reflection probes in sight ask for more texels than their pages hold, so some show their captures at a smaller resolution.", core::Log::Level::Info);
    current.degradations.add(Degradation3D::Kind::LightProbeGridTiles, current.lightProbeGrids.countRefused(), "The pages of the light probes have no room for every grid in sight, so some give no light and their surfaces take the ambient light of the world.", core::Log::Level::Info);

    // The pairs of eyes choose whether they draw in one pass of two views once each eye knows what it draws, before any view makes its images, which hold a layer for each eye of a pair that draws in one pass, and only the views that draw on their own make images of one view.
    current.mergeEyes();
    for (std::size_t index = 0; index < current.viewCount; ++index) {
        State::View& view = current.views[index];
        if (view.picks) {
            continue;
        }

        current.prepareSurfaces(view);
        current.prepareOutlines(view);
        current.preparePostMasks(view);
        current.prepareStereoImages(view);
        if (view.eyeLayer == -1) {
            current.prepareTarget(view);
        }

        current.prepareTransparency(view);
        current.prepareSplats(view);
    }

    for (std::size_t index = 0; index < current.viewCount; ++index) {
        if (current.views[index].picks) {
            continue;
        }

        current.stats.instances += current.views[index].instances;
        current.stats.culled += current.views[index].culled;
        current.stats.distanceCulled += current.views[index].distanceCulled;
        current.stats.occlusionCulled += current.views[index].occlusionCulled;
        current.stats.lodDraws += current.views[index].lodDraws;
        current.stats.lights += static_cast<std::size_t>(current.views[index].lights.counts[0] + current.views[index].lights.counts[1]);
        current.stats.lightsCut += current.views[index].lightsCut;
        current.stats.decals += current.views[index].decals.size();
        current.stats.decalsCut += current.views[index].decalsCut;
        current.stats.reflectionProbes += current.views[index].reflectionProbes.size();
        current.stats.reflectionProbesCut += current.views[index].reflectionProbesCut;
        current.stats.lightProbeGrids += current.views[index].lightProbeGrids.size();
        current.stats.lightProbeGridsCut += current.views[index].lightProbeGridsCut;
        current.stats.fogVolumes += current.views[index].fogVolumes.size();
        current.stats.fogVolumesCut += current.views[index].fogVolumesCut;
    }

    for (std::size_t index = 0; index < current.viewCount; ++index) {
        State::View& view = current.views[index];
        if (view.eyeLayer == 1) {
            continue;
        }

        current.prepareLightBuffers(view);
        if (!view.picks) {
            current.prepareClusters(view);
        }
    }

    current.prepareShadows();

    // The budget of the streaming logs its own warning.
    static_cast<void>(current.degradations.count(Degradation3D::Kind::StreamedLevels, {}, current.device.getStreaming().reduced, "The streamed textures and meshes that the app draws need more memory than the streaming budget, so some draw with smaller levels. Raise the budget with \"graphics.setStreaming\"."));

    // The palettes, the morph weights and the attributes of the worlds that the frame draws reach their images before the textures of the frame upload, and before the renderer takes the changes of the worlds, which the teleports of their instances are part of.
    for (State::WorldBuffer& buffer : current.buffers) {
        if (buffer.drawn) {
            const std::shared_ptr<RenderWorld3D> world = buffer.world.lock();
            current.stats.uploadedBytes += buffer.deformations.update(current.device, current.composer, *world, current.preskinProgram.has_value());
            current.stats.uploadedBytes += buffer.attributes.update(current.device, current.composer, *world);
        }
    }
}

void Renderer3D::upload(graphics::FrameComposer& composer) {
    State& current = *state;
    for (State::WorldBuffer& buffer : current.buffers) {
        if (!buffer.drawn) {
            continue;
        }

        // The time of the world moves once for each frame that draws it, and a world new to its buffer starts without a frame before.
        const std::shared_ptr<RenderWorld3D> world = buffer.world.lock();
        world->advanceTime(current.frameSeconds);
        buffer.previousTime = buffer.timed ? buffer.time : world->getTime();
        buffer.time = world->getTime();
        buffer.timed = true;
        current.writeInstances(buffer, *world);
    }

    current.updateScenes();
    current.updateLightmapBake();
    for (std::size_t index = 0; index < current.viewCount; ++index) {
        State::View& view = current.views[index];
        const State::WorldBuffer& buffer = current.buffers[view.buffer];
        current.writeStream(view.stream, buffer);
        current.writeArguments(view.stream);
        current.writeShells(view.stream.shells, buffer, view.world->getInstances());
        if (view.leader == index) {
            current.writeCaps(view, buffer);
        }

        current.writeCulling(view);
    }

    for (State::WorldBuffer& buffer : current.buffers) {
        current.writeStream(buffer.shadowStream, buffer);
        current.writeArguments(buffer.shadowStream);
        if (!buffer.shadowStream.shells.entries.empty()) {
            current.writeShells(buffer.shadowStream.shells, buffer, buffer.world.lock()->getInstances());
        }
    }

    current.debugLines.begin();
    for (std::size_t index = 0; index < current.viewCount; ++index) {
        State::View& view = current.views[index];
        current.gatherDebugLines(view);
    }

    current.debugLines.upload(current.device);

    // The views of cells reach no destination of the frame, so their passes join the graph here, before those of every entry, and whatever draws their images in the frame shows them as they are now.
    for (std::size_t index = 0; index < current.viewCount; ++index) {
        if (!current.views[index].cells) {
            continue;
        }

        // clang-format off
        composer.getRenderGraph().addStep("haylen-cells3d", [this, &composer, index](const graphics::RenderGraph&) {
            renderView(composer, index);
            state->landCells(state->views[index]);
        });
        // clang-format on
    }

    if (!current.waitingCells.empty()) {
        // clang-format off
        composer.getRenderGraph().addStep("haylen-cells3d", [&current](const graphics::RenderGraph&) {
            for (const std::shared_ptr<ViewCells3D>& cells : current.waitingCells) {
                current.clearCells(*cells);
            }
        });
        // clang-format on
    }

    // A view holds still while it draws through the camera and the matrices of the frame before, its world keeps its instances and its lights, it draws the same surfaces with the same meshes, materials and textures, none of which a render target, and the time of its world stays where it draws surface shaders, which may move with it.
    for (std::size_t index = 0; index < current.viewCount; ++index) {
        State::View& view = current.views[index];
        const State::WorldBuffer& buffer = current.buffers[view.buffer];
        view.block.time = static_cast<float>(buffer.time);
        view.block.previousTime = static_cast<float>(buffer.previousTime);
        view.previousSkyTime = std::exchange(view.skyTime, current.findSkyTime(view, buffer.time));
        view.patternStart = WorldPattern3D::wrap(view.world->getOrigin());
        if (view.eyeLayer == 0) {
            State::writeStereoBlock(view, current.views[*view.partner]);
        }

        current.planFog(view);
        const bool reflectionsKept = current.writeReflectionEnvironments(view);
        const bool lightsKept = view.writtenLights == view.lights && !view.recordsChanged && reflectionsKept;
        const bool timeKept = !view.readsTime || buffer.time == buffer.previousTime;
        const bool drawsKept = view.digest == view.previousDigest;
        const bool still = view.history && view.cameraKept && lightsKept && timeKept && drawsKept && view.steadyProjection == view.previousSteadyProjection && view.viewMatrix == view.previousViewMatrix && !buffer.changed && !buffer.deformations.hasChanged();
        view.stillFrames = still ? view.stillFrames + 1 : 0;

        current.planPaths(view, buffer);
        if (view.coarse) {
            view.shadingRates.write(current.device, {.width = view.width, .height = view.height, .contrast = view.camera.shadingRateContrast, .exposure = view.exposure, .number = view.slotFrame, .stillFrames = view.stillFrames});
            current.stats.uploadedBytes += ShadingRates3D::kBlockSize;
        }

        // The second eye of a pair that draws in one pass of two views reads the lights and the shadows of the first.
        if (view.eyeLayer == 1) {
            continue;
        }

        if (view.writtenLights != view.lights) {
            current.device.writeBuffer(view.lightsBuffer, 0, std::as_bytes(std::span(&view.lights, 1)));
            view.writtenLights = view.lights;
            current.stats.uploadedBytes += sizeof(State::LightsBlock);
        }

        // The block of the shadows reaches only the programs of a view with tiles, so a view without shadows sends none.
        if (view.shadows.hasTiles() && view.writtenShadows != view.shadows.block) {
            current.device.writeBuffer(view.shadowsBuffer, 0, std::as_bytes(std::span(&view.shadows.block, 1)));
            view.writtenShadows = view.shadows.block;
            current.stats.uploadedBytes += sizeof(ShadowPlanner3D::Block);
        }
    }
}

bool Renderer3D::readsScreen() const {
    return false;
}

// The passes of a view depend on what its draws find as they run, such as the pipelines that still compile, so they run in one step of the render graph.
void Renderer3D::addOffscreenPasses(graphics::FrameComposer& composer, std::size_t entry) {
    if (entry < State::kTransitionEntry) {
        composer.getRenderGraph().addStep("haylen-view3d", [this, &composer, entry](const graphics::RenderGraph&) { renderView(composer, entry); });
    }
}

void Renderer3D::addCompositePasses(graphics::FrameComposer&, std::size_t entry, graphics::FrameTarget& target) {
    target.addPass("haylen-composite3d", [this, entry, &target](const graphics::RenderGraph&) { composite(entry, target.getPass()); });
}

// The passes of a view stand in the debug groups of its steps inside the group of the view, and each effect in a group of its name, so a capture of the GPU shows the frame of 3D by its parts.
void Renderer3D::renderView(graphics::FrameComposer& composer, std::size_t entry) {
    State::View& view = state->views[entry];
    if (view.picks) {
        composer.pushDebugGroup("haylen-pick3d");
        state->renderPick(view);
        composer.popDebugGroup();
        return;
    }

    composer.pushDebugGroup("haylen-environments3d");
    state->lightLayers.render();
    state->environments.bake(state->frame);
    state->reflectionProbes.render();
    state->lightProbeGrids.render();
    composer.popDebugGroup();
    composer.pushDebugGroup("haylen-decals3d");
    state->decalAtlas.render(state->frame);
    composer.popDebugGroup();
    state->preskinCasters();
    if (view.prepares) {
        state->renderPreparation(view);
    } else if (view.probeFace) {
        state->renderProbeFace(view);
    } else if (view.impostor) {
        state->renderImpostor(view);
    } else {
        state->renderView(view);
    }
}

// The surfaces that a preparation waits for blank no view of the app, so their count leaves the frame with it, while the tiles of spot and point lights that a view of the app reads keep theirs.
void Renderer3D::State::renderPreparation(View& view) {
    composer.pushDebugGroup("haylen-shadows3d");
    drawLocalShadows();
    composer.popDebugGroup();

    const std::size_t waited = stats.waitingDraws;
    prepareCasters(view);
    renderView(view);
    view.waiting = view.waiting || stats.waitingDraws > waited || preparedShadowsWait || view.awaitsSky;
    stats.waitingDraws = waited;
}

// The surfaces that a face of a reflection probe waits for blank no view of the app, so their count leaves the frame with it, and the face draws again in the next one.
void Renderer3D::State::renderProbeFace(View& view) {
    composer.pushDebugGroup("haylen-probe-face3d");
    drawLocalShadows();
    const std::size_t waited = std::exchange(stats.waitingDraws, 0);
    renderView(view);
    view.waiting = view.waiting || waited > 0;
    stats.waitingDraws = waited;
    composer.popDebugGroup();
}

// The view draws its G-buffer and then each value of its surfaces over it, which the bake writes into its images. A cell whose pipelines still compile draws again in the next frame, and the draws it waits for blank no view of the app, so their count leaves the frame with it. The cells share the slots of the views, so none leaves a history to the next.
void Renderer3D::State::renderImpostor(View& view) {
    static constexpr std::array<DebugView3D, ImpostorBakes3D::kValues> kValues{DebugView3D::BaseColor, DebugView3D::Metallic, DebugView3D::Occlusion};
    composer.pushDebugGroup("haylen-impostor3d");
    const std::size_t waited = std::exchange(stats.waitingDraws, 0);
    cullCopies(view);
    drawSurfaces(view);
    for (std::size_t value = 0; value < kValues.size(); ++value) {
        view.debugView = kValues[value];
        drawDebugValues(view, impostors.getValues(value));
    }

    view.debugView = kValues.front();
    if (stats.waitingDraws == 0) {
        impostors.write(*view.impostor, {.depth = view.surfaceDepths[view.depthIndex].get(), .normals = view.surfaceNormals.get(), .reconstruction = makeReconstruction(view), .emptyDepth = depth.reversedDepth ? 0.0F : 1.0F});
    }

    view.drawnFrame = 0;
    stats.waitingDraws = waited;
    composer.popDebugGroup();
}

// A view waits for its own draws and for the shadows that it reads, whichever view draws them, and never for the draws of another view.
bool Renderer3D::State::isWaiting(const View& view, std::size_t before) const noexcept {
    const bool shadowsWait = localShadowsWait || (cascadesWait && shadowsHeld == view.leader + 1);
    return shadowsWait || stats.waitingDraws > before;
}

void Renderer3D::State::renderView(View& view) {
    const std::size_t before = stats.waitingDraws;

    // The second eye of a pair that the first eye drew in passes of two views shows the second layer of the light that the steps of the first left, and draws only the depth of its target.
    composer.pushDebugGroup("haylen-view3d");
    if (view.eyeLayer == 1) {
        const View& first = views[*view.partner];
        view.light = first.light;
        view.additive = {};
        view.untoned = {};
        drawTargetDepth(view);
        composer.popDebugGroup();
        view.waiting = first.waiting || stats.waitingDraws > before;
        return;
    }

    cullCopies(view);
    if (view.tracer) {
        TraceScene3D& scene = *buffers[view.buffer].scene;
        composer.pushDebugGroup("haylen-paths3d");
        scene.renderTextures();
        view.tracer->trace(*pathPrograms, composer, scene);
        composer.popDebugGroup();
    }

    composer.pushDebugGroup("haylen-shadows3d");
    drawShadows(view);
    composer.popDebugGroup();
    if (view.gathersFog) {
        composer.pushDebugGroup("haylen-fog3d");
        fillFog(view);
        composer.popDebugGroup();
    }

    stats.waitingDraws += view.awaitsFog ? 1U : 0U;
    composer.pushDebugGroup("haylen-gbuffer3d");
    drawSurfaces(view);
    if (view.anchorCamera != nullptr && !isWaiting(view, before)) {
        anchors.measure({.composer = composer, .shaders = shaders, .camera = *view.anchorCamera, .depth = view.surfaceDepths[view.depthIndex].get(), .farDepth = depth.reversedDepth ? 0.0F : 1.0F, .viewMatrix = view.viewMatrix, .reconstruction = makeReconstruction(view)});
    }

    if (view.sceneDepth && !isWaiting(view, before)) {
        sceneDepths.draw({.composer = composer, .shaders = shaders, .target = *view.sceneDepth, .depth = view.surfaceDepths[view.depthIndex].get(), .layered = view.eyeLayer == 0, .farDepth = depth.reversedDepth ? 0.0F : 1.0F, .viewMatrix = view.viewMatrix, .reconstruction = makeReconstruction(view)});
    }

    if (view.debugView != DebugView3D::None) {
        drawDebugView(view);
        composer.popDebugGroup();
    } else {
        drawOutlines(view);
        drawPostMasks(view);
        composer.popDebugGroup();

        composer.pushDebugGroup("haylen-effects3d");
        runEffects(view);
        view.settling = view.settling || (view.tracer && view.tracer->isGathering());
        drawScreenShadows(view);
        measureShadingRates(view);
        composer.popDebugGroup();

        composer.pushDebugGroup("haylen-surfaces3d");
        drawView(view);
        drawReactive(view);
        drawUntoned(view);
        composer.popDebugGroup();
    }

    answerLevels(view);

    // A view that skipped draws whose pipelines still compile shows nothing, keeps no light, exposure or depth of its target from the frame and starts its history over, so it shows no surface missing.
    if (isWaiting(view, before)) {
        view.waiting = true;
        view.drawnFrame = 0;
        composer.popDebugGroup();
        return;
    }

    composer.pushDebugGroup("haylen-post3d");
    view.light = view.eyeLayer == 0 ? view.stereoColor.get() : view.target.getTexture().getResource()->getImage();
    view.additive = getAdded(view);
    drawEyeLight(view);
    runPostEffects(view, PostEffect3D::Stage::Scene);
    antialias(view);
    keepLight(view);
    if (view.adapts && !view.lockedExposure.isValid()) {
        adaptExposure(view);
    }

    runPostEffects(view, PostEffect3D::Stage::Lens);
    rescale(view);
    drawDisplay(view);
    keepColors(view);
    composer.popDebugGroup();

    drawTargetDepth(view);
    composer.popDebugGroup();

    // A view whose casters of the depth of its target waited keeps its light and its history, and lands nothing in its target. A view of a capture also waits for the first light of the reflection probes that it sees, so every tile of an image shows them.
    view.waiting = isWaiting(view, before) || (view.capture != 0 && (view.awaitsSky || reflectionProbes.isWaiting() || lightProbeGrids.isWaiting()));
}

void Renderer3D::setFrameSeconds(float seconds) noexcept {
    state->frameSeconds = seconds;
    state->elapsedSeconds += seconds;
}

void Renderer3D::setDebugView(DebugView3D value) {
    state->checkDebugView(value);
    state->debugView = value;
}

DebugView3D Renderer3D::getDebugView() const noexcept {
    return state->debugView;
}

void Renderer3D::setReducedMotion(bool value) noexcept {
    state->reducedMotion = value;
}

std::optional<PathTracing3D::Progress> Renderer3D::findPathTracing(const Camera3D& camera) const {
    if (!camera.pathTracing) {
        return std::nullopt;
    }

    const ViewEffect3D::Support support = state->deviceSupport.getSupport(Degradation3D::Kind::PathTracing);
    if (support.state != ViewEffect3D::Support::State::Supported) {
        return PathTracing3D::Progress{.state = PathTracing3D::State::Unsupported, .total = camera.pathTracing->samples, .reason = support.reason};
    }

    // clang-format off
    const auto found = std::ranges::find_if(state->views, [this, &camera](const State::View& view) {
        return view.tracer && view.capture == 0 && view.drawnFrame == state->frame && view.givenCamera == camera;
    });
    // clang-format on
    return found != state->views.end() ? found->tracer->getProgress() : PathTracing3D::Progress{.total = camera.pathTracing->samples};
}

std::optional<QualityAdaptation3D> Renderer3D::getQualityAdaptation() const {
    requireRunning();
    if (!state->qualityController.isRunning()) {
        return std::nullopt;
    }

    QualityAdaptation3D adaptation = state->adaptation;
    adaptation.facesPerFrame = std::min(adaptation.facesPerFrame, state->quality.reflectionProbes.facesPerFrame);
    adaptation.measured = state->device.getGpu().getCapabilities().gpuTiming;
    return adaptation;
}

void Renderer3D::setHeat(platform::ThermalState thermal, bool powerSaving) noexcept {
    state->qualityController.setHeat(thermal, powerSaving);
}

void Renderer3D::setGpuTime(const std::optional<gpu::Device::GpuFrameTime>& time, double interval) {
    State& current = *state;
    current.gpuTime = time;
    current.frameInterval = interval;
    if (time) {
        current.qualityController.addFrame(*time, interval, current.qualityUses);
    } else if (!current.device.getGpu().getCapabilities().gpuTiming) {
        current.qualityController.followHeat();
    }

    current.takeAdaptation();
}

void Renderer3D::setParameters(std::string_view collection, std::string_view uniform, std::span<const float> numbers) {
    Parameters3D::checkSceneName(uniform);
    state->parameters.set(collection, uniform, numbers);
    state->forgetParameters();
}

void Renderer3D::setParameters(std::string_view collection, std::string_view uniform, math::Color color) {
    Parameters3D::checkSceneName(uniform);
    state->parameters.set(collection, uniform, color);
    state->forgetParameters();
}

bool Renderer3D::removeParameters(std::string_view collection) noexcept {
    state->forgetParameters();
    return state->parameters.remove(collection);
}

const Parameters3D& Renderer3D::getParameters() const noexcept {
    return state->parameters;
}

std::uint32_t Renderer3D::getLightBudget() const noexcept {
    return state->lightBudget;
}

// The change that waited hears that another one took its place only once the new one waits, so its callback finds the renderer as it stays.
void Renderer3D::setQuality(const Quality3D& value, QualityCallback done, core::Lifetime owner) {
    requireRunning();
    State& current = *state;
    value.check(current.shaders.getFeatures(), current.lightBudget);
    const QualityCallback guarded = done ? owner.guard(std::move(done)) : QualityCallback();
    const std::optional<State::QualityChange> replaced = std::exchange(current.qualityChange, State::QualityChange{.value = value, .done = guarded, .owner = std::move(owner)});
    std::erase_if(current.preparations, [](const State::PreparationJob& job) { return job.forQuality; });
    if (replaced && replaced->done) {
        replaced->done(false);
    }
}

const Quality3D& Renderer3D::getQuality() const {
    requireRunning();
    return state->quality;
}

bool Renderer3D::isChangingQuality() const noexcept {
    return state->qualityChange.has_value();
}

void Renderer3D::setScreenHeadroom(float value) {
    if (!std::isfinite(value) || value < 1.0F) {
        throw std::invalid_argument("The headroom of the screen that the 3D renderer maps the light of its views to must be a number of 1 or more.");
    }

    state->screenHeadroom = value;
}

void Renderer3D::setScreenColorSpace(graphics::Texture::ColorSpace value) {
    if (value == graphics::Texture::ColorSpace::Linear) {
        throw std::invalid_argument("The screen that the 3D renderer draws its views onto shows the colors of sRGB or of Display P3, never linear colors.");
    }

    state->screenColorSpace = value;
}

void Renderer3D::setPixelsPerPoint(float value) {
    if (!std::isfinite(value) || value <= 0.0F) {
        throw std::invalid_argument("The pixels in a point of the screen that the 3D renderer draws outlines with must be a number above 0.");
    }

    state->pixelsPerPoint = value;
}

bool Renderer3D::isSettling() const noexcept {
    return state->settling;
}

// The output draws the light of the view through the grading and the tone mapping of its camera into its area of the destination.
void Renderer3D::State::drawOutput(const View& view, const graphics::FramePass& pass, bool over, const TurnBlock& turn) {
    gpu::Device& gpu = device.getGpu();
    gpu.applyPipeline(getOutputPipeline(pass, over, view.tone->value, getOutputVariant(view), view.channels));
    gpu.applyBindings(makeOutputBindings(view));
    const OutputBlock output = makeOutputBlock(view);
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.applyUniforms(kOutputBlock, std::as_bytes(std::span(&output, 1)));
    gpu.draw(0, 3, 1);
}

void Renderer3D::State::clearCells(ViewCells3D& cells) {
    if (!cells.isEmpty()) {
        return;
    }

    const gpu::Device::ColorAttachment color{.image = cells.getImage().getColorAttachment(0), .load = gpu::Device::Load::Clear, .clear = math::Color::transparent()};
    composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-cells3d-clear"});
    composer.endPass();
    ++stats.passes;
    cells.finishClear();
}

void Renderer3D::State::landCells(View& view) {
    ViewCells3D& cells = *view.cells;
    clearCells(cells);
    if (view.waiting) {
        return;
    }

    const graphics::RenderTarget& image = cells.getImage();
    const math::Vec2 size = image.getSize();
    const gpu::Device::ColorAttachment color{.image = image.getColorAttachment(0), .load = gpu::Device::Load::Keep};
    composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-cells3d-pass"});
    ++stats.passes;

    gpu::Device& gpu = device.getGpu();
    gpu.applyViewport(view.area);
    const graphics::FramePass pass{.kind = graphics::FramePass::Kind::Image, .transparent = true, .color = image.getTexture().getFormat(), .bounds = {0.0F, 0.0F, size.x, size.y}};
    const gpu::SurfaceTurn::Matrix turned = gpu::SurfaceTurn::turnClip(kIdentity, gpu.getPassTurns());
    const TurnBlock turn{.turn = {turned[0], turned[1], turned[4], turned[5]}};
    for (const std::uint32_t cell : cells.getChanged()) {
        gpu.applyScissor(cells.getArea(cell));
        drawOutput(view, pass, false, turn);
        ++stats.drawCalls;
    }

    composer.endPass();
    cells.finishDrawing();
}

// The output reads the light of the view, the color table of its grading, its automatic exposure, the light that its blended surfaces add to what lies behind it and the light of its surfaces without tone mapping, as its variant has them.
gpu::Device::Bindings Renderer3D::State::makeOutputBindings(const View& view) {
    const graphics::Texture& table = view.camera.post.grading.lut;
    device.requestLevels(table);
    gpu::Device::Bindings bindings;
    bindings.textures[0] = view.light;
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    if (table.isValid()) {
        bindings.textures[1] = table.getResource()->getImage();
        bindings.samplers[1] = table.getResource()->getSampler();
    }

    // The second eye of a pair that draws in one pass of two views takes the exposure that the first measured over both.
    if (view.adapts) {
        const View& measured = view.eyeLayer == 1 ? views[*view.partner] : view;
        const graphics::RenderTarget& exposure = measured.lockedExposure.isValid() ? measured.lockedExposure : measured.adapted[measured.adaptedIndex];
        bindings.textures[2] = exposure.getTexture().getResource()->getImage();
        bindings.samplers[2] = bindings.samplers[0];
    }

    if (view.additive.isValid()) {
        bindings.textures[3] = view.additive;
        bindings.samplers[3] = bindings.samplers[0];
    }

    // The light of the surfaces without tone mapping keeps the size of the image of the view, which the effects of the view may scale, so the output filters it.
    if (view.untoned.isValid()) {
        bindings.textures[4] = view.untoned;
        bindings.samplers[4] = linearSampler;
    }

    return bindings;
}

// The colors that the last effect of the display or the output returned reach the area of the view in the destination, encoded there when no effect of the output encoded them, with the added light of a view that keeps it encoded apart from the colors that the surfaces cover.
void Renderer3D::State::presentColors(const View& view, const graphics::FramePass& pass, bool over, const TurnBlock& turn) {
    gpu::Device& gpu = device.getGpu();
    preparePresentShader();
    const bool encodes = !view.runsOutput && view.camera.outputColorSpace != graphics::Texture::ColorSpace::Linear;
    const bool adds = encodes && view.additive.isValid();
    gpu.applyPipeline(getPresentPipeline(pass, over, adds, view.eyeLayer >= 0, view.channels));

    gpu::Device::Bindings bindings;
    bindings.textures[0] = view.light;
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    if (adds) {
        bindings.textures[1] = view.additive;
        bindings.samplers[1] = bindings.samplers[0];
    }

    gpu.applyBindings(bindings);
    const PresentBlock present{.settings = {static_cast<float>(view.lines), static_cast<float>(view.parity), encodes ? 1.0F : 0.0F, 0.0F}, .area = {view.area.x, view.area.y, view.area.width, view.area.height}, .display = {view.peak, view.wideGamut ? 1.0F : 0.0F, static_cast<float>(std::max(view.eyeLayer, 0)), 0.0F}};
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.applyUniforms(kOutputBlock, std::as_bytes(std::span(&present, 1)));
    gpu.draw(0, 3, 1);
}

// The image of the view covers its area of the destination, inside its scissor, replacing what lies there when the view clears to its color or its background image and over it otherwise.
void Renderer3D::composite(std::size_t entry, const graphics::FramePass& pass) {
    State& current = *state;
    if (entry >= State::kLensEntry) {
        current.compositeLens(current.lenses[entry - State::kLensEntry], pass);
        return;
    }

    if (entry >= State::kTransitionEntry) {
        current.compositeTransition(current.transitions[entry - State::kTransitionEntry], pass);
        return;
    }

    const State::View& view = current.views[entry];
    const math::Rect2D clip = view.scissor.intersection(pass.bounds);
    if (view.waiting || view.picks || view.impostor || clip.isEmpty()) {
        return;
    }

    gpu::Device& gpu = current.device.getGpu();
    gpu.applyViewport(view.area);
    gpu.applyScissor(clip);
    const bool clearsColor = view.camera.clear == Camera3D::Clear::Color || view.camera.clear == Camera3D::Clear::Image || view.camera.clear == Camera3D::Clear::Environment;
    const gpu::SurfaceTurn::Matrix turned = gpu::SurfaceTurn::turnClip(State::kIdentity, gpu.getPassTurns());
    const State::TurnBlock turn{.turn = {turned[0], turned[1], turned[4], turned[5]}};
    if (view.displays) {
        current.presentColors(view, pass, !clearsColor, turn);
    } else {
        current.drawOutput(view, pass, !clearsColor, turn);
    }

    ++current.stats.drawCalls;
    if (!view.outlineDraws.empty()) {
        current.drawOutlineEdge(view, pass, clip);
    }

    if (view.debugCount > 0) {
        current.drawDebugLines(view, pass, clip);
    }
}

// The outlines of the view draw over its image in its destination, and each eye of a pair that draws in one pass of two views draws its layer of the outlines that the first eye drew.
void Renderer3D::State::drawOutlineEdge(const View& view, const graphics::FramePass& pass, const math::Rect2D& clip) {
    const bool encodes = view.camera.outputColorSpace != graphics::Texture::ColorSpace::Linear;
    const Outline3D::Edge edge{
        .pass = pass,
        .area = view.area,
        .clip = clip,
        .pixelsPerPoint = getViewPixelsPerPoint(view),
        .lines = static_cast<float>(view.lines),
        .parity = static_cast<float>(view.parity),
        .toOutput = getOutputSpace(view.camera.outputColorSpace).toOutput,
        .encodes = encodes,
        .channels = view.channels,
        .seconds = reducedMotion ? std::optional<double>() : elapsedSeconds,
        .layer = view.eyeLayer,
    };
    const View& drawn = view.eyeLayer == 1 ? views[*view.partner] : view;
    if (drawn.outline.drawEdge(device, *outlineShader, edge)) {
        ++stats.drawCalls;
    }
}

// The lines of the debug drawing of the view draw over its image and its outlines in its destination, through its camera without jitter, so they hold still while its antialiasing moves the view, and each eye of a pair that draws in one pass of two views tests its layer of the depth that the first eye drew.
void Renderer3D::State::drawDebugLines(const View& view, const graphics::FramePass& pass, const math::Rect2D& clip) {
    if (!debugShader) {
        debugShader = shaders.get("debug3d");
    }

    const View& drawn = view.eyeLayer == 1 ? views[*view.partner] : view;
    const DebugLines3D::Edge edge{
        .pass = pass,
        .area = view.area,
        .clip = clip,
        .viewMatrix = view.viewMatrix,
        .projection = view.steadyProjection,
        .pixelsPerPoint = pixelsPerPoint,
        .depth = view.debugTests ? drawn.surfaceDepths[drawn.depthIndex].get() : gpu::Device::Image{},
        .reconstruction = makeReconstruction(view),
        .lines = static_cast<float>(view.lines),
        .parity = static_cast<float>(view.parity),
        .toOutput = getOutputSpace(view.camera.outputColorSpace).toOutput,
        .encodes = view.camera.outputColorSpace != graphics::Texture::ColorSpace::Linear,
        .channels = view.channels,
        .layer = view.eyeLayer,
    };
    debugLines.draw(device, *debugShader, edge, view.debugFirst, view.debugCount);
    ++stats.drawCalls;
}

void Renderer3D::State::drawLights(DebugDraw3D& draw) {
    const std::shared_ptr<const RenderWorld3D> world = draw.getWorld();
    if (!world) {
        return;
    }

    for (const lighting3d::Light3D& light : world->getLights()) {
        if (light.visible) {
            DebugShapes3D::drawLight(draw, light, {light.color.r, light.color.g, light.color.b, 1.0F}, {});
        }
    }
}

void Renderer3D::State::drawBounds(DebugDraw3D& draw) {
    const std::shared_ptr<const RenderWorld3D> world = draw.getWorld();
    if (!world) {
        return;
    }

    const RenderWorld3D::Instances instances = world->getInstances();
    for (std::size_t place = 0; place < instances.meshes.size(); ++place) {
        if (instances.visible[place] != 0) {
            DebugShapes3D::drawBounds(draw, *world, {.slot = instances.slots[place], .generation = instances.generations[instances.slots[place]]}, kBoundsColor, {});
        }
    }
}

void Renderer3D::State::markShadows(const DebugDraw3D& draw) {
    for (std::size_t index = 0; index < viewCount; ++index) {
        if (views[index].debug.get() == &draw) {
            views[index].showsShadows = true;
        }
    }
}

// The volume of a tile is what its projection sees, the cube of clip space with the range of depth of the device. The cascades follow the camera of the view that they shade, which stands inside them, so they show as the tint of the surfaces that take each one.
void Renderer3D::State::gatherDebugLines(View& view) {
    const ShadowPlanner3D::Plan& plan = views[view.leader].shadows;
    if (view.showsShadows) {
        const math::Mat4 fromUnit = math::Mat4::depthRangeConversion(math::Mat4::DepthRange::ZeroToOne, depth.depthRange);
        const std::span<const ShadowCache3D::Entry> entries = shadowCache.getEntries();
        for (const ShadowPlanner3D::Request& request : plan.requests) {
            if (request.entry) {
                const math::Mat4& projection = entries[shadowCache.getPlaced(*request.entry)].tile.viewProjection;
                view.debug->drawBox({{-1.0F, -1.0F, 0.0F}, {1.0F, 1.0F, 1.0F}}, projection.getInverse() * fromUnit, kShadowVolumeColor, {});
            }
        }
    }

    const std::span<const DebugDraw3D::Line> lines = view.debug->getLines();
    view.debugFirst = debugLines.add(lines);
    view.debugCount = lines.size();
    if (!view.showsShadows) {
        return;
    }

    float nearest = 0.0F;
    for (std::size_t cascade = 0; cascade < plan.cascadeCount; ++cascade) {
        const float farthest = plan.block.splits[cascade];
        debugLines.addBand(nearest, farthest, kCascadeColors[cascade]);
        nearest = farthest;
    }

    view.debugCount += plan.cascadeCount;
}

// A view whose lines test their depth keeps the depth of its surfaces in a G-buffer, where the device samples the depth images of the views and the app keeps the variants of the surfaces that draw a G-buffer.
void Renderer3D::State::prepareDebug(View& view) {
    view.debugTests = false;
    degradations.add(Degradation3D::Kind::DebugDrawings, view.debug->isFull() ? 1 : 0, "A 3D view drew more lines or labels of debug drawings than a frame keeps, so it left the rest out. Draw less in the drawers of the debug drawings.");

    const std::span<const DebugDraw3D::Line> lines = view.debug->getLines();
    if (!view.showsShadows && std::ranges::none_of(lines, [](const DebugDraw3D::Line& line) { return line.style.depthTest; })) {
        return;
    }

    constexpr std::array<std::string_view, 1> kGBuffer{"gbuffer"};
    const bool samples = deviceSupport.samplesDepth();
    const bool kept = !shaders.getFeatures().findMissing(kGBuffer).has_value();
    if (samples && kept) {
        view.debugTests = true;
        return;
    }

    degradations.add(Degradation3D::Kind::DebugDepth, 1, samples ? "The app leaves out both \"screenEffects\" and \"transmission\" in \"graphics3d.features\" of \"haylen.json\", which keep the depth of the surfaces of 3D views, so the lines of the debug drawings of 3D draw over every surface. Add one of them to hide the lines behind surfaces." : "This device samples no depth image of 3D views, so the lines of the debug drawings of 3D draw over every surface.");
}

void Renderer3D::State::DebugDrawerEntry::disconnect() {
    if (state == nullptr) {
        return;
    }

    State& owning = *std::exchange(state, nullptr);
    if (handle != 0 && owning.drawings.isPresent()) {
        owning.drawings.remove(std::exchange(handle, 0));
    }

    std::erase_if(owning.debugDrawers, [this](const std::shared_ptr<DebugDrawerEntry>& entry) { return entry.get() == this; });
}

// The drawings of the debug plugin hand every drawer each drawing they fill, so the drawer draws only into the drawing of the view of its renderer that they fill now.
void Renderer3D::State::DebugDrawerEntry::draw(debug::DebugDrawClient target) {
    if (state == nullptr || blocked || owner.isEnded() || state->filling == nullptr) {
        return;
    }

    DebugDraw3D& filled = *state->filling;
    if (target.getObject().self != static_cast<void*>(static_cast<debug::DebugDrawProvider*>(&filled))) {
        return;
    }

    const std::shared_ptr<DebugDrawerEntry> alive = shared_from_this();
    drawer(filled);
}

void Renderer3D::State::removeDebugDrawers() {
    for (const std::shared_ptr<DebugDrawerEntry>& entry : debugDrawers) {
        if (entry->handle != 0 && drawings.isPresent()) {
            drawings.remove(std::exchange(entry->handle, 0));
        }

        entry->state = nullptr;
    }

    debugDrawers.clear();
}

core::Connection Renderer3D::addDebugDrawer(std::string name, DebugDrawer drawer, core::Lifetime owner) {
    requireRunning();
    if (name.empty()) {
        throw std::invalid_argument("A debug drawing of 3D views needs a name, such as \"navigation3d\".");
    }

    if (!drawer) {
        throw std::invalid_argument(std::format("The debug drawing of 3D views \"{}\" needs a drawer.", name));
    }

    State& current = *state;
    auto entry = std::make_shared<State::DebugDrawerEntry>();
    entry->state = &current;
    entry->name = std::move(name);
    entry->drawer = std::move(drawer);
    entry->owner = std::move(owner);
    if (current.drawings.isPresent()) {
        entry->handle = current.drawings.add(entry->name, entry->getClient(), 0);
    }

    current.debugDrawers.push_back(entry);
    return core::Connection(std::weak_ptr<core::Connection::Link>(entry));
}

// The drawers leave the drawings they joined and join the new ones.
void Renderer3D::setDrawings(debug::DrawingsClient value) {
    State& current = *state;
    for (const std::shared_ptr<State::DebugDrawerEntry>& entry : current.debugDrawers) {
        if (entry->handle != 0 && current.drawings.isPresent()) {
            current.drawings.remove(std::exchange(entry->handle, 0));
        }
    }

    current.drawings = value;
    if (!current.drawings.isPresent()) {
        return;
    }

    for (const std::shared_ptr<State::DebugDrawerEntry>& entry : current.debugDrawers) {
        entry->handle = current.drawings.add(entry->name, entry->getClient(), 0);
    }
}

// A drawer whose owner ended leaves the drawings before they fill the views of the frame, and a capture draws no debug drawing.
void Renderer3D::drawDebug(const DebugDrawer& mark) {
    State& current = *state;
    if (!current.drawing) {
        throw std::logic_error("The debug drawings of 3D views draw only while the frame draws.");
    }

    // clang-format off
    std::erase_if(current.debugDrawers, [&current](const std::shared_ptr<State::DebugDrawerEntry>& entry) {
        if (!entry->owner.isEnded()) {
            return false;
        }

        if (entry->handle != 0 && current.drawings.isPresent()) {
            current.drawings.remove(std::exchange(entry->handle, 0));
        }

        entry->state = nullptr;
        return true;
    });
    // clang-format on

    for (std::size_t index = 0; index < current.viewCount; ++index) {
        State::View& view = current.views[index];
        if (view.capture != 0) {
            continue;
        }

        view.debug->append(debugDraw);
        if (!current.drawings.isPresent()) {
            continue;
        }

        current.filling = view.debug.get();
        try {
            current.drawings.draw(view.debug->getClient());
            if (mark) {
                mark(*view.debug);
            }
        } catch (...) {
            current.filling = nullptr;
            throw;
        }

        current.filling = nullptr;
        current.postDebugLabels(view);
    }
}

// The labels of a view on the screen go to the drawings at the point of the screen where the camera without jitter sees them, in design units, unless they lie behind the camera or outside the view.
void Renderer3D::State::postDebugLabels(const View& view) {
    const std::span<const DebugDraw3D::Label> labels = view.debug->getLabels();
    if (!view.onScreen || labels.empty()) {
        return;
    }

    const math::Mat4 viewProjection = view.steadyProjection * view.viewMatrix;
    const graphics::Viewport& viewport = composer.getViewport();
    for (const DebugDraw3D::Label& label : labels) {
        const math::Vec4 clip = viewProjection * math::Vec4{label.position.x, label.position.y, label.position.z, 1.0F};
        if (!(clip.w > 0.0F)) {
            continue;
        }

        const float x = clip.x / clip.w;
        const float y = clip.y / clip.w;
        if (std::fabs(x) > 1.0F || std::fabs(y) > 1.0F) {
            continue;
        }

        const math::Vec2 pixel{view.area.x + (x * 0.5F + 0.5F) * view.area.width, view.area.y + (0.5F - y * 0.5F) * view.area.height};
        drawings.drawLabel(viewport.toDesign(pixel), view.debug->getText(label), label.style.size, label.color);
    }
}

// The views let go of their worlds, and the buffers of worlds that no longer exist go back to the device.
void Renderer3D::endFrame() noexcept {
    State& current = *state;
    current.drawing = false;
    current.sessions.endFrame(current.frame);
    current.endMotion();
    current.parameters.keepDrawn();
    current.transitions.clear();
    current.lensImages.resize(current.lenses.size());
    current.lenses.clear();
    current.prepareQuality();
    current.settling = false;

    // A frame that failed drew none of the faces, preparations and captures that it planned, so the next one draws them again.
    const bool committed = current.composer.hasCommittedFrame();
    if (!committed) {
        current.lightProbeGrids.dropRays();
    }

    const bool skyFollows = current.environments.isFollowing(current.frame);
    for (std::size_t index = 0; index < current.viewCount; ++index) {
        State::View& view = current.views[index];
        view.settling = view.settling || (skyFollows && view.environment);
        if (view.probeFace) {
            // A face whose environment waits for its ambient light would keep a dark world, so it draws again too.
            const bool waited = !committed || view.waiting || view.awaitsSky || (view.environment && !view.environment->ambient);
            if (view.probeFace->owner == ProbeFace3D::Slot::Owner::ReflectionProbe) {
                current.reflectionProbes.finishFace(view.probeFace->index, waited);
            } else {
                current.lightProbeGrids.finishFace(view.probeFace->index, waited);
            }
        } else if (committed && view.prepares) {
            current.finishPreparedFrame(view);
        } else if (committed && view.capture != 0 && !view.picks && !current.captures.empty() && !view.waiting) {
            current.finishCaptureFrame(view);
        }

        const bool flows = view.readsTime && view.world && view.world->getTimeScale() > 0.0F;
        current.settling = current.settling || flows || view.adapts || view.settling || State::changesLevels(view) || (view.outline.isPulsing() && !current.reducedMotion);
        if (view.stillFrames > 0 && !view.picks) {
            ++current.stats.stillViews;
        }

        // A view settled once it draws, without jitter, the image that its effects and antialiasing keep, which the frames after it draw again while nothing changes. The exposure that its camera adapts moves on the GPU, which the frame never waits for, so it plays no part.
        if (view.stillFrames > 0 && !view.jittered && !view.settling && !State::changesLevels(view)) {
            ++current.stats.settledViews;
        }

        view.world.reset();
        view.heldEnvironment.reset();
        view.effects.clear();
        view.effectNames.clear();
        view.tone.reset();
        view.antialiasing.reset();
        view.postEffects.clear();
        view.postEntries.clear();
        view.partEffects.clear();
        view.lockedExposure = {};
        view.depthTarget = {};
        view.cells.reset();
    }

    debugDraw.finishFrame();
    current.viewCount = 0;
    current.numberedViews = 0;
    current.waitingCells.clear();
    current.eyePairs.clear();
    current.depthTargets.clear();
    current.shadowsHeld = 0;
    for (State::WorldBuffer& buffer : current.buffers) {
        buffer.drawn = false;
    }

    std::erase_if(current.buffers, [](const State::WorldBuffer& buffer) { return buffer.world.expired(); });
    current.anchors.prune();
}

} // namespace haylen::graphics3d
