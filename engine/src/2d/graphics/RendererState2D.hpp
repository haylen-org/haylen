#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "2d/graphics/BlendDraw2D.hpp"
#include "2d/graphics/BlurDraw2D.hpp"
#include "2d/graphics/BlurPyramid2D.hpp"
#include "2d/graphics/BoxInstance2D.hpp"
#include "2d/graphics/BufferDraw2D.hpp"
#include "2d/graphics/Canvas2D.hpp"
#include "2d/graphics/Command2D.hpp"
#include "2d/graphics/DistanceFieldDraw2D.hpp"
#include "2d/graphics/DrawItem2D.hpp"
#include "2d/graphics/DrawnBoxes2D.hpp"
#include "2d/graphics/FadeEdge2D.hpp"
#include "2d/graphics/GlassDraw2D.hpp"
#include "2d/graphics/GpuInstance2D.hpp"
#include "2d/graphics/GpuVertex2D.hpp"
#include "2d/graphics/GradientRamps2D.hpp"
#include "2d/graphics/GroupAtlas2D.hpp"
#include "2d/graphics/GroupImage2D.hpp"
#include "2d/graphics/GroupScope2D.hpp"
#include "2d/graphics/LightDraw2D.hpp"
#include "2d/graphics/LightInstance2D.hpp"
#include "2d/graphics/LitTargets2D.hpp"
#include "2d/graphics/MeshFringe2D.hpp"
#include "2d/graphics/MetaballDraw2D.hpp"
#include "2d/graphics/PassLayout2D.hpp"
#include "2d/graphics/PassTarget2D.hpp"
#include "2d/graphics/PathTessellation2D.hpp"
#include "2d/graphics/PolygonMesh2D.hpp"
#include "2d/graphics/Program2D.hpp"
#include "2d/graphics/Shade2D.hpp"
#include "2d/graphics/StaticBatchResource2D.hpp"
#include "2d/graphics/StrokeBuilder2D.hpp"
#include "2d/graphics/TextPainter2D.hpp"
#include "2d/graphics/VectorAtlas2D.hpp"
#include "2d/lighting/ShadowMap2D.hpp"
#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/2d/graphics/Glass2D.hpp"
#include "haylen/2d/graphics/ImageBlend2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/2d/graphics/SpriteFlip2D.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedObject.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/FrameSource.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/ImageOutline.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::graphics {
class TextureResource;
} // namespace haylen::graphics

namespace haylen::graphics2d {

struct MaterialResource2D;

// Everything a renderer records during a frame, and the GPU objects it keeps across frames.
struct RendererState2D {
    // A texture from end to end, in texture coordinates.
    static constexpr math::Rect2D kWholeTexture{0.0F, 0.0F, 1.0F, 1.0F};

    // Batches this large convert their instances on the worker pool while the frame thread takes its own share.
    static constexpr std::size_t kParallelThreshold = 8192;
    static constexpr std::size_t kParallelGrain = 4096;
    static constexpr int kLightTextureSize = 128;
    static constexpr int kMetaballTextureSize = 64;
    static constexpr int kQuadCorners = 4;
    static constexpr int kRingCorners = 10;
    static constexpr std::size_t kProgramCount = 26;

    // The middle of a shape draws apart from its edge once it covers this many pixels of the destination. On an Adreno 610 a middle of 28,000 pixels saves the GPU about nothing, since its draw call costs as much, and one of 54,000 saves a quarter of the time of its card.
    static constexpr float kLeastMiddlePixels = 49152.0F;

    // How the programs write the colors of a draw: straight for a blend that takes them so, premultiplied by the shader for a blend that expects them so, and as they are for a draw whose colors hold their alpha already, whose tint, coverage and fade then scale every channel.
    enum class OutputColors : std::uint8_t {
        Straight,
        Premultiply,
        Premultiplied,
    };

    // The variants of the sprite, mesh and shape programs for the draws outside every fade: `direct` for a texture whose filter is not `PixelArt` and `solid` for the white texture. Plain glyphs have the first one alone.
    static constexpr std::uint8_t kDirectFeature = 1;
    static constexpr std::uint8_t kSolidFeature = 2;

    // The variants of the composites by the steps they take: the distortion and the split of the colors, the image before bloom and blur alone, the rest after them, a lookup texture, an image that nothing grades and whose tones and grain stay as they are, and the tones. The bits from `kTonesFeature` on count the variants of the tones: 1 maps them by the curve of the uniforms, or by the exposure alone after bloom or blur, and the numbers past it each by one curve of `Renderer2D::ToneMapping`.
    static constexpr std::uint8_t kEffectsFeature = 1;
    static constexpr std::uint8_t kFirstFeature = 2;
    static constexpr std::uint8_t kFinishFeature = 4;
    static constexpr std::uint8_t kLookupFeature = 8;
    static constexpr std::uint8_t kPlainFeature = 16;
    static constexpr std::uint8_t kTonesFeature = 32;

    // The variant of the light programs for directional lights, which shine alike on every pixel.
    static constexpr std::uint8_t kDirectionalFeature = 1;
    using DirectionalVariant = std::pair<Program2D, std::string_view>;
    static constexpr std::array<DirectionalVariant, 4> kDirectionalVariants{{{Program2D::Light, "light_directional"}, {Program2D::ShadowedLight, "light_shadowed_directional"}, {Program2D::UniformLight, "light_uniform_directional"}, {Program2D::ShadowedUniformLight, "light_uniform_shadowed_directional"}}};

    // The variants of the filter program, which copies an image without them, by the reads of `BlurKernel2D` for a blur, and the shrink of an image of exactly twice the size.
    static constexpr std::uint8_t kShrinkFeature = 1;
    static constexpr std::uint8_t kBlurFeature = 2;
    static constexpr std::uint8_t kNearBlurFeature = 3;
    static constexpr std::uint8_t kWideBlurFeature = 4;
    static constexpr std::uint8_t kHalfFeature = 5;
    static constexpr std::array<std::string_view, 6> kFilterVariants{"filter", "filter_shrink", "filter_blur", "filter_blur_near", "filter_blur_wide", "filter_shrink_half"};

    // The bind slots of the programs of the renderer, which their sources declare with `layout(binding = ...)` and `getProgram` checks against the reflection of their packages. Every program reads its view projection from the vertex block slot, its fade and the form of its texture from the draw block slot and the lighting of lit passes from the lit block slot, which the shader library reserves.
    static constexpr int kVertexBlock = 0;
    static constexpr std::uint32_t kVertexBlockSize = 112;
    static constexpr std::uint32_t kLitBlockSize = 32;
    static constexpr int kFragmentBlock = 1;
    static constexpr int kPolygonBlock = 2;
    static constexpr int kDrawBlock = 6;
    static constexpr std::uint32_t kDrawBlockSize = 128;
    static constexpr int kLitBlock = 7;
    static constexpr int kTurnBlock = 1;
    static constexpr int kSpriteTexture = 0;
    static constexpr int kSpriteSampler = 0;
    static constexpr int kNormalTexture = 1;
    static constexpr int kPartMask = 1;
    static constexpr int kBatchTextures = 25;
    static constexpr int kLightShape = 0;
    static constexpr int kLightSurface = 1;
    static constexpr int kLightInfo = 2;
    static constexpr int kLightShadow = 3;
    static constexpr int kLightShapeSampler = 0;
    static constexpr int kLightSurfaceSampler = 1;
    static constexpr int kLightShadowSampler = 2;
    static constexpr int kCompositeScene = 0;
    static constexpr int kCompositeLight = 1;
    static constexpr int kCompositeEmission = 2;
    static constexpr int kCompositeDistortion = 3;
    static constexpr int kCompositeBloom = 4;
    static constexpr int kCompositeLut = 5;
    static constexpr int kFilterSource = 0;
    static constexpr int kBlurSharp = 0;
    static constexpr int kBlurAtlas = 1;
    static constexpr int kBlurMap = 2;
    static constexpr int kBackdropImage = 0;
    static constexpr int kBackdropMask = 1;
    static constexpr int kBackdropCopy = 2;
    static constexpr int kBlendFrom = 0;
    static constexpr int kBlendTo = 1;
    static constexpr int kMetaballField = 0;
    static constexpr int kDistanceField = 0;

    // A clip that `pushClip` opened: a scissor of the canvas, or a mask of its shape, with the number of groups and masks open around it when it opened, which `popClip` must find again.
    struct OpenClip {
        bool masked = false;
        std::size_t depth = 0;
    };

    // The submissions numbered so far on the frame thread, where one engine runs at a time.
    static std::uint64_t submissions;

    graphics::Device& device;
    core::JobSystem& jobs;

    // The composer of the frames, which orders the canvases with the entries of the other renderers, and the renderer that records them as its entries.
    graphics::FrameComposer& composer;
    graphics::FrameSource& frameSource;

    graphics::Texture white;
    DebugView2D debugView = DebugView2D::None;
    graphics::Texture light;
    graphics::Texture metaball;
    // A transparent texel, which the composite of a canvas whose draws take the lights alike reads as its emission.
    graphics::Texture transparent;
    // The corners of a quad in the order of a triangle strip, and after them the ones of a ring, which goes around the quad between its corners and the ones halfway to its middle.
    graphics::GpuObject<gpu::Device::Buffer> quad;

    // One instance that covers the unit square, which post-processing materials draw with.
    graphics::GpuObject<gpu::Device::Buffer> screen;

    // The packages of the programs of the renderer, read from the engine when it starts, and their pipelines.
    std::vector<graphics::Shader> packages;
    std::unordered_map<std::uint64_t, graphics::GpuObject<gpu::Device::Pipeline>> pipelines;
    gpu::Device::PixelFormat lightFormat = gpu::Device::PixelFormat::Rgba8;

    // One row of the shadow atlas per shadowed light of the frame, written every frame that draws lights.
    graphics::GpuObject<gpu::Device::Image> shadowImage;
    int shadowRows = 0;
    std::vector<float> shadowTexels;

    std::vector<GpuInstance2D> instances;
    std::vector<GpuInstance2D> upload;
    std::vector<GpuInstance2D> splats;
    std::vector<GpuVertex2D> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<std::uint32_t> uploadIndices;
    std::vector<BlendDraw2D> blends;
    std::vector<DrawItem2D> items;
    std::vector<Command2D> commands;
    std::vector<Canvas2D> canvases;

    // The canvas of each entry that the canvases gave the frame composer, which moves as a group closes before the canvas it draws over.
    std::vector<std::size_t> entryCanvases;
    std::vector<math::Rect2D> clips;

    // The parts of their textures that shapes show, in texture coordinates, which the draws name by their place from 1.
    std::vector<math::Rect2D> parts;
    std::vector<std::uint32_t> clipStack;

    // The edges of the open fades from the outermost and how many of them the fades below each open fade hold. The fades that draws take are ranges of the fade edges of the frame, each the open edges that reach into the clip of its draws, and the last one is kept for the clip it was taken for until the open fades change.
    std::vector<FadeEdge2D> openFadeEdges;
    std::vector<std::uint32_t> fadeMarks;
    std::vector<FadeEdge2D> fadeEdges;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> fades;
    std::optional<std::uint32_t> fadeClip;
    std::uint32_t fade = 0;
    std::vector<int> layerOffsets;

    // The transform and the tint that the next draw takes, which the pushes of the open canvas made, the ones each push replaced, and the clips that `pushClip` opened. A canvas starts without them, and the groups and masks inside it keep them. A transform that squashes the plane flat, such as the one of a panel that grows from nothing, and one with a number that is not finite show no draw.
    math::Transform2D transform{};
    bool transformShows = true;
    math::Color tint = math::Color::white();
    std::vector<math::Transform2D> transforms;
    std::vector<math::Color> tints;
    std::vector<OpenClip> openClips;
    std::vector<Shade2D> shades;
    std::vector<std::uint8_t> uniformBytes;
    std::vector<graphics::TextureResource*> shadeTextures;
    std::vector<LightDraw2D> lights;
    std::vector<BufferDraw2D> bufferDraws;
    std::vector<LightInstance2D> lightInstances;
    std::vector<lighting2d::ShadowMap2D::Segment> segments;
    std::vector<MetaballDraw2D> metaballs;
    std::vector<DistanceFieldDraw2D> distanceFields;
    std::vector<LitTargets2D> litTargets;

    // The glass draws of the frame with their shapes.
    std::vector<GlassDraw2D> glasses;
    std::vector<GpuInstance2D> glassInstances;

    // The open groups and masks from the outermost, the clips, fades and layer offsets of the canvases they draw over, the images of every group of the frame, and the atlas with the order in which it takes them.
    std::vector<GroupScope2D> groups;
    std::vector<std::uint32_t> savedClips;
    std::vector<FadeEdge2D> savedFadeEdges;
    std::vector<std::uint32_t> savedFadeMarks;
    std::vector<int> savedLayerOffsets;
    std::vector<GroupImage2D> groupImages;
    GroupAtlas2D groupAtlas;
    GroupAtlas2D fieldAtlas;
    std::vector<std::size_t> groupOrder;
    std::vector<std::size_t> blurOrder;
    std::vector<math::Rect2D> blurRegions;

    // What a canvas drew since it copied what lies below its groups or behind its glasses, and the pixels that the glasses of one blur read.
    DrawnBoxes2D drawnBoxes;
    std::vector<math::Rect2D> glassRegions;

    // The box that draws the gradient of the mask of a group, kept so the stops of a gradient drawn every frame allocate nothing once they have grown.
    Box2D maskBox;
    std::vector<std::shared_ptr<StaticBatchResource2D>> retainedBatches;
    std::vector<std::shared_ptr<MaterialResource2D>> retainedMaterials;

    // The number of the submission the frame goes into, unique across every renderer of the process, which a resource the frame already keeps alive carries so it is kept once.
    std::uint64_t epoch = ++submissions;

    // Reused by the draws that build their instances, vertices, outlines, curves or nine-slice patches before recording them, so drawing allocates nothing once they have grown.
    std::vector<GpuInstance2D> scratchInstances;
    std::vector<GpuVertex2D> scratchVertices;
    std::vector<math::Vec2> polygonPoints;
    std::vector<std::uint32_t> polygonCounts;
    std::vector<NineSlice2D::Patch> patches;
    std::vector<math::Vec2> curvePoints;

    // Reused by the submission of every frame: the draw items of a canvas in their sorted order, the instance ranges of the commands in draw order, and the shadowed lights with their canvases.
    std::vector<std::uint32_t> itemOrder;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> placements;
    std::vector<std::pair<LightDraw2D*, const Canvas2D*>> shadowCasts;

    // The corners of the outlines that the sprites of the frame draw instead of their quads, two floats each in the order of triangle strips, with the outline and the flips and the mipmap level of the last strip, which the sprites that follow with the same frame share. The state holds the last outline, so no other outline takes its place in memory while a sprite compares with it.
    std::vector<float> outlineStrips;
    std::shared_ptr<const graphics::ImageOutline> lastOutline;
    SpriteFlip2D lastFlip{};
    std::size_t lastLevel = 0;
    std::uint32_t lastCornerFirst = 0;

    graphics::GpuObject<gpu::Device::Buffer> instanceBuffer;
    std::size_t instanceCapacity = 0;
    graphics::GpuObject<gpu::Device::Buffer> vertexBuffer;
    std::size_t vertexCapacity = 0;
    graphics::GpuObject<gpu::Device::Buffer> indexBuffer;
    std::size_t indexCapacity = 0;
    graphics::GpuObject<gpu::Device::Buffer> lightBuffer;
    std::size_t lightCapacity = 0;
    graphics::GpuObject<gpu::Device::Buffer> cornerBuffer;
    std::size_t cornerCapacity = 0;

    // The streaming buffers above count as one `RendererBuffers` object with their bytes in the debug statistics.
    static debug::ObjectCounter& bufferCounter;
    std::size_t bufferBytes = 0;
    debug::TrackedObject buffersTracked{bufferCounter};

    VectorAtlas2D vectors;

    // The ramps of the gradients that boxes draw.
    GradientRamps2D ramps;

    StrokeBuilder2D strokes;
    PolygonMesh2D polygons;
    MeshFringe2D meshFringe;

    // Turns the layout of every text draw into instances, reusing its batches from draw to draw.
    TextPainter2D painter;

    // The canvas overlays, which run as a canvas closes, and whether they are drawing, which keeps them from running inside each other.
    core::Signal<Renderer2D&> overlays;
    bool drawingOverlays = false;

    math::Rect2D pixelRect{};
    math::Rect2D visibleRect{};
    math::Vec2 framebufferSize{};
    std::uint64_t frame = 0;
    std::uint32_t sequence = 0;
    int layerOffset = 0;

    // The y that every draw of a list which draws as one thing stands at in its canvas, or none outside of such a list.
    std::optional<float> listStanding;
    bool canvasOpen = false;
    Renderer2D::Stats stats{};

    RendererState2D(graphics::Device& graphicsDevice, core::JobSystem& jobSystem, graphics::FrameComposer& frameComposer, graphics::FrameSource& renderer) : device(graphicsDevice), jobs(jobSystem), composer(frameComposer), frameSource(renderer), white(graphicsDevice.getWhiteTexture()), vectors(graphicsDevice, jobSystem), ramps(graphicsDevice), painter(white, vectors) {}

    [[nodiscard]] gpu::Device& getGpu() noexcept {
        return device.getGpu();
    }

    // Returns the open canvas, and throws when no canvas is active.
    [[nodiscard]] Canvas2D& getCanvas();

    // Tells whether the open canvas draws into an image that lasts longer than its frame: a render target, a capture that is not drawn again in every frame or the picture that reads the screen back.
    [[nodiscard]] bool isKeptImage() const;

    // Returns the rectangle in pixels of its destination, the screen, a render target or a capture, that a canvas covers.
    [[nodiscard]] math::Rect2D getPassRect(const Canvas2D& canvas) const;

    // Returns how many pixels of its destination one unit of the open canvas covers through the transform of the next draw, along the axis the view stretches the most.
    [[nodiscard]] float getPixelsPerUnit();

    // Returns how many units of the next draw one pixel of its destination spans, along the axis the view and the transform of the draw stretch the least.
    [[nodiscard]] float getPixelSize();

    // Returns how many units of the open canvas one pixel of its destination spans, along the axis the view stretches the least.
    [[nodiscard]] float getCanvasPixelSize();

    // Returns the pixels of the destination of the open canvas in the units of the next draw, or nothing when its view or the transform of the draw turns or skews them.
    [[nodiscard]] std::optional<TextPainter2D::PixelGrid> getPixelGrid();

    // The canvas that text paints into, with the pixels that one of its units covers for the next draw.
    [[nodiscard]] TextPainter2D::Target getTextTarget();

    // Adds the batches of the painter with the order, sorted by the y, and clears the painter for the next text.
    void addText(const DrawOrder2D& order, float sortY);

    // Tells whether a draw with the order shows in the open canvas under the transform of the next draw.
    [[nodiscard]] bool accepts(const DrawOrder2D& order);

    // Tells whether the open canvas shows the draws of the order, which its visibility mask may leave out.
    [[nodiscard]] bool isVisible(const DrawOrder2D& order);

    // Tells whether the draws of the open canvas under the transform of the next draw may cover a pixel, which those of a canvas that takes less than a pixel do not.
    [[nodiscard]] bool coversPixels();

    // Sets the transform that the next draw takes.
    void place(const math::Transform2D& value) noexcept;

    // Keeps the texture or the baked batch alive until the frame is submitted. The texture of a draw is a flat image of colors that the device filters, while `keep` takes a texture of a material of any kind.
    void retain(const graphics::Texture& texture);
    void keep(const graphics::Texture& texture);
    void retain(const std::shared_ptr<StaticBatchResource2D>& batch);

    void openCanvas(Canvas2D next);

    // Drops the transforms, tints and clips of `pushClip` that the draws of a canvas took, as a new canvas and the overlays of a canvas start without them.
    void clearPlacement() noexcept;
    void closeCanvas();
    void resetFrame();

    // Throws when a draw would sample the image its canvas draws into, which no GPU can read and write in one pass.
    void requireReadable(const graphics::TextureResource* texture);

    // Returns the render target that a canvas about to open draws into, its own or the one of the open capture, or nothing for the screen and for a group.
    [[nodiscard]] const graphics::RenderTarget* findTarget(const Canvas2D& canvas) const;

    // Throws when the last pass of the post-processing of a canvas, which draws into its render target, would sample that target.
    static void requireReadablePostProcess(const Canvas2D& canvas, const graphics::RenderTarget& target);

    // Throws for the depth of a render target and for a texture in a format that the device does not filter, which a draw reads only through a texture of a material that asks for it.
    static void requireColors(const graphics::TextureResource& texture);

    // Opens a fade over the open fades with the edges of the rectangle that fade, and closes the last one.
    void pushFade(const math::Rect2D& rect, const Renderer2D::Fade& value);
    void popFade();

    // Closes every open fade, as a new canvas or the overlays of a canvas start without them.
    void clearFades() noexcept;

    // Returns the fade that a draw with the clip takes, 0 when no open edge reaches into the clip, which throws `std::length_error` when more than `Renderer2D::kMaxFadeEdges` do.
    [[nodiscard]] std::uint32_t getFade(std::uint32_t clip);

    // Tells whether an edge of the fade of a draw reaches into one of its quads. A draw of sprites or shapes that lies where the fade keeps everything, such as the content in the middle of an area that scrolls, takes no fade and draws with the small programs.
    [[nodiscard]] bool isFaded(const DrawItem2D& item, std::span<const GpuInstance2D> data) const noexcept;

    // The standing y is the point a y-sorted canvas sorts the draw by, which the transform of the draw moves, and a draw of the batch program names every texture of its batch, the first one being the texture of the draw.
    DrawItem2D& addItem(Program2D program, const DrawOrder2D& order, graphics::TextureResource* texture, float standingY, std::span<const graphics::Texture> textures = {});

    // Scales the coverage of the instances or vertices a distortion draw recorded by its distortion, so their alpha adds up in the distortion map.
    static void scaleCoverage(std::span<GpuInstance2D> data, Program2D program, float distortion) noexcept;
    static void scaleCoverage(std::span<GpuVertex2D> data, float distortion) noexcept;

    // Returns the area of the open clip in the units of the draws, grown by a pixel of the canvas, since the edges of a clip land on whole pixels, or nothing while no clip is open.
    [[nodiscard]] std::optional<math::Rect2D> getClippedArea();

    // Tells whether an instance of a draw reaches into the open clip. The quad of an effect grows in its shader and a material may bring a vertex shader that moves the quads, so their draws always count as shown.
    [[nodiscard]] bool isShown(Program2D program, const DrawOrder2D& order, std::span<const GpuInstance2D> data);

    // Tells the same of the triangles of a mesh.
    [[nodiscard]] bool isShown(const DrawOrder2D& order, std::span<const GpuVertex2D> meshVertices);

    // Records a draw of instances and returns its item, or null for a draw that the open clip hides whole, which records nothing.
    DrawItem2D* addInstances(Program2D program, const DrawOrder2D& order, const graphics::Texture& texture, std::span<const GpuInstance2D> data, float standingY, std::uint8_t features = 0);

    // Makes the instances of the item draw the strip of the outline, mirrored as the sprite flips, instead of the quad, which stays for a sprite drawn so small that its mipmaps fill about all of it.
    void addOutline(DrawItem2D& item, const std::shared_ptr<const graphics::ImageOutline>& outline, const graphics::Texture& texture, const SpriteInstance2D& sprite);

    // The pixels of the source that a pixel of the destination spans along the side that the sprite shrinks the most, above 1 for a sprite drawn smaller than its source.
    [[nodiscard]] float getTexelsPerPixel(const SpriteInstance2D& sprite);
    void writeCorner(math::Vec2 corner, SpriteFlip2D flip);

    // Records a shape whose quad reaches a pixel of the destination past its edge, where the edge fades out, and half its softness further. A shape stands on the lowest point of its turned rectangle.
    void addShape(const Shape2D& shape, const DrawOrder2D& order);

    // Records the instance of a shape. A modest GPU pays for the whole edge of a shape at every pixel that its program draws, so a large opaque shape draws its middle as a rectangle of one color and only the band around it with the shape program.
    DrawItem2D* addShapeInstance(const Shape2D& shape, const graphics::Texture& texture, float margin, const DrawOrder2D& order, float standingY);

    // The rectangle of whole pixels that the fill of a shape covers in one opaque color, or nothing for a shape that draws whole.
    [[nodiscard]] std::optional<math::Rect2D> getMiddle(const Shape2D& shape, const DrawOrder2D& order);

    // Makes the instance of the item draw the band between the quad and the middle of its shape.
    void addBand(DrawItem2D& item, const Shape2D& shape, float margin, const math::Rect2D& middle);

    // The part of its texture that a shape shows, in texture coordinates.
    [[nodiscard]] static math::Rect2D getTexturePart(const Shape2D& shape) noexcept;

    // The place of the part that a shape shows in the parts of the frame, from 1, or 0 for a whole texture.
    [[nodiscard]] std::uint32_t getPart(const Shape2D& shape);

    // Records a box: its outer shadows from the last one up, its body, its inner shadows from the last one up and its outline, each with the shape program where it can and otherwise with the variant of the box program of its features. Every part stands on the bottom of the body.
    void addBox(const math::Rect2D& rect, const Box2D& box, const DrawOrder2D& order);

    // Records one part of a box.
    void addBoxPart(const BoxInstance2D::Part& part, float margin, const DrawOrder2D& order, float standingY);

    // Records a glass of the shape, which stands where the shape would and reads the corners of the shape moved out by the reach of its quad and of its refraction.
    void addGlass(const Shape2D& shape, const Glass2D& glass, const DrawOrder2D& order);

    // Records a glass of the polygon of the shape, from triangles that `PolygonTessellation2D::getGlass` made, which the placement takes into the units of the draw.
    void addPolygonGlass(const Shape2D& shape, const Glass2D& glass, const PathTessellation2D::Triangles& triangles, const math::Transform2D& placement, const DrawOrder2D& order);

    // Returns a progressive blur of the open canvas as the frame draws it, with its radii in pixels of the destination and its area, given in the coordinates of the pushed transforms, in the units of the canvas.
    [[nodiscard]] BlurDraw2D makeProgressiveBlur(const BlurMap2D& map, float radius, const std::optional<math::Transform2D>& area);

    // Meshes stand on their lowest vertex unless the draw names the y it stands on, and one that the open clip hides whole records nothing.
    void addMesh(const graphics::Texture& texture, std::span<const GpuVertex2D> meshVertices, std::span<const std::uint32_t> meshIndices, const DrawOrder2D& order, std::optional<float> standingY = std::nullopt);

    // Adds a mesh placed by the transform, which stands on the y.
    void addPlacedMesh(const graphics::Texture& texture, std::span<const GpuVertex2D> meshVertices, std::span<const std::uint32_t> meshIndices, const math::Transform2D& placement, const DrawOrder2D& order, float standingY, const math::Rect2D& part = kWholeTexture);

    // Adds a mesh of white vertices whose alpha holds their coverage, tinted by the color and placed by the transform.
    void addTintedMesh(const graphics::Texture& texture, std::span<const GpuVertex2D> meshVertices, std::span<const std::uint32_t> meshIndices, math::Color color, const math::Transform2D& placement, const DrawOrder2D& order);

    // Adds a shade that copies the values a material has now, for the post-processing passes of the frame.
    std::uint32_t addMaterialShade(const Material2D& material);

    // Returns how the programs write the colors of a draw of a blend mode through `haylen_output`, whose vertex stages take it as `haylen_output_premultiply`.
    [[nodiscard]] static OutputColors getOutputColors(graphics::BlendMode::Type mode) noexcept;

    // Returns the pipeline blend of a blend mode, which mixes what the shader wrote with the target, so every mode but `premultiplied` blends the straight colors of a draw.
    [[nodiscard]] static gpu::Device::Blend blendState(graphics::BlendMode::Type mode) noexcept;

    // Tells whether the pass draws the lit programs, whose light map comes after it.
    [[nodiscard]] static bool isLitPass(PassTarget2D target) noexcept;

    // Tells whether a draw takes a small program of its kind, whose vertex stage finds the whole color of the draw, so its fragment stage reads no block of the draw.
    [[nodiscard]] static bool isSmall(Program2D program, std::uint8_t features) noexcept;

    // Tells whether a program writes its colors multiplied by their alpha whatever the blend of the draw, as the small programs of shapes and glyphs do, which scale one color by the coverage of the pixel.
    [[nodiscard]] static bool writesPremultiplied(Program2D program, std::uint8_t features) noexcept;

    // The blend of the pipelines of the view of overdraw, which stands beside the blend modes in the keys of the pipelines: it multiplies what lies under a draw by the blend color of the pass and leaves out what the shader writes.
    static constexpr std::uint8_t kOverdrawBlend = 0xFF;

    // Returns the pipeline of a program, blend mode and pass target, creating it on first use. The light program takes the blend of the light instead.
    [[nodiscard]] gpu::Device::Pipeline getPipeline(Program2D program, std::uint8_t blend, PassTarget2D target, const PassLayout2D& layout, std::uint8_t features = 0);

    // Returns the name in its package of the program, in the version that writes exactly the images of the pass and in its variant of the features.
    [[nodiscard]] static std::string_view getProgramName(Program2D program, PassTarget2D target, std::uint8_t features);

    // Returns the features of the variant of the batch program that reads the fewest textures and still holds a count of them.
    [[nodiscard]] static std::uint8_t getBatchFeatures(std::size_t textures) noexcept;

    // Returns the pipeline of a material for the program it replaces, which lives with the material's shader, and the program with its bind slots.
    [[nodiscard]] gpu::Device::Pipeline getMaterialPipeline(MaterialResource2D& material, Program2D program, std::uint8_t blend, PassTarget2D target, const PassLayout2D& layout);
    [[nodiscard]] const graphics::Shader::Program& getMaterialProgram(MaterialResource2D& material, Program2D program, PassTarget2D target);

    // Grows a stream buffer to hold at least the needed number of elements.
    void ensureBuffer(graphics::GpuObject<gpu::Device::Buffer>& buffer, std::size_t& capacity, std::size_t needed, std::size_t elementSize, bool isIndexBuffer);

    // Reads the packages of the programs of the renderer and starts compiling them in the background, so the first draws that make them do not wait for a cold compiler.
    void loadPrograms();

  private:
    // A program of the renderer: its package, its program in the package, and where it draws into lit canvases the names of its versions that write all of their images and the scene and the emission alone.
    struct ProgramSource {
        std::size_t package = 0;
        std::string_view program;
        std::string_view lit;
        std::string_view litColors;
    };

    // A vertex input of a program, which a pipeline reads from one of its buffers at an offset.
    struct Input {
        std::string_view name;
        int buffer = 0;
        int offset = 0;
        gpu::Device::VertexFormat format = gpu::Device::VertexFormat::Float;
    };

    // The vertex buffers, inputs and primitive of the programs that share a layout, whose inputs come in groups, since the variants of the box program read the inputs of their features.
    struct Layout {
        std::array<gpu::Device::VertexBufferLayout, gpu::Device::kMaxVertexBuffers> buffers{};
        std::size_t bufferCount = 0;
        std::array<std::span<const Input>, 5> inputs{};
        gpu::Device::Primitive primitive = gpu::Device::Primitive::TriangleStrip;
        gpu::Device::IndexType indexType = gpu::Device::IndexType::None;
    };

    // The colors a pipeline writes for a pass target, with their formats, masks and blends.
    struct Targets {
        std::array<gpu::Device::ColorTarget, gpu::Device::kMaxColorTargets> colors{};
        std::size_t count = 1;
    };

    struct CompositeVariant {
        std::uint8_t features;
        std::string_view program;
        std::string_view lighting;
    };

    static const std::array<std::span<const std::uint8_t> (*)(), 16> kPackages;
    static const std::array<ProgramSource, kProgramCount> kPrograms;
    static const std::array<Input, 9> kSpriteInputs;
    static const std::array<Input, 11> kBatchInputs;
    static const std::array<Input, 13> kRecolorInputs;
    static const std::array<Input, 15> kEffectInputs;
    static const std::array<Input, 15> kGradientTextInputs;
    static const std::array<Input, 9> kShapeInputs;
    static const std::array<Input, 10> kLightInputs;
    static const std::array<Input, 3> kMeshInputs;
    static const std::array<Input, 1> kQuadInputs;
    static const std::array<Input, 7> kBoxInputs;
    static const std::array<Input, 1> kBoxBorderInputs;
    static const std::array<Input, 4> kBoxSideInputs;
    static const std::array<Input, 1> kBoxShapeInputs;
    static const std::array<Input, 1> kBoxDashInputs;
    static const std::array<Input, 3> kBoxGradientInputs;
    static const std::array<Input, 7> kBoxShadowInputs;

    // The variants of the box program by their features and those of the shadow program by whether their corners take a shape, each first unlit, then for the four images of a lit pass and then for its scene and emission alone.
    static const std::array<std::string_view, 48> kBoxVariants;
    static const std::array<std::string_view, 6> kBoxShadowVariants;

    // The variants of the batch program by the features that `getBatchFeatures` returns, from the one of the most textures, and those of the filtered image blend, in the same three groups.
    static const std::array<std::string_view, 9> kBatchVariants;
    static const std::array<std::string_view, 3> kFilteredBlendVariants;
    static const std::array<std::array<std::string_view, 2>, 3> kFastVariants;

    // The variants of the composites, each without the lighting and with it, which the finish never reads.
    static const std::array<CompositeVariant, 25> kCompositeVariants;

    [[nodiscard]] const graphics::Shader::Program& getProgram(Program2D program, PassTarget2D target, std::uint8_t features);
    gpu::Device::Pipeline addPipeline(Program2D program, std::uint8_t blend, PassTarget2D target, const PassLayout2D& layout, std::uint8_t features);
    [[nodiscard]] static std::uint64_t pipelineKey(Program2D program, std::uint8_t blend, PassTarget2D target, const PassLayout2D& layout, std::uint8_t features = 0) noexcept;
    [[nodiscard]] static gpu::Device::Blend lightBlend(std::uint8_t blend) noexcept;
    [[nodiscard]] static std::size_t materialVariant(Program2D program, PassTarget2D target);

    // Returns how many pixels of the destination of the open canvas one unit of the placement covers along each of its axes.
    [[nodiscard]] math::Vec2 getAxisPixels(const math::Transform2D& placement);
    [[nodiscard]] static bool reachesInto(const FadeEdge2D& edge, const math::Rect2D& area) noexcept;
    static void checkOrder(Program2D program, const DrawOrder2D& order, std::span<const graphics::Texture> textures, const Canvas2D& canvas);
    void requireReadableSources(Program2D program, const DrawOrder2D& order, const graphics::TextureResource* texture, std::span<const graphics::Texture> textures, const Canvas2D& canvas);

    // Records a glass that reads around the shape out to the margin and its refraction, and returns its draw.
    GlassDraw2D& recordGlass(const Shape2D& shape, const Glass2D& glass, float margin, const DrawOrder2D& order);

    // Returns the index of the shade of a draw, reusing the last shade when the draw shades the same way.
    [[nodiscard]] std::uint32_t getShade(Program2D program, const DrawOrder2D& order, std::span<const graphics::Texture> textures);
    [[nodiscard]] std::uint32_t pushShade(Shade2D shade, const Material2D& material);
    [[nodiscard]] static Layout describeLayout(Program2D program, std::uint8_t features);
    [[nodiscard]] static Layout describeBoxLayout(Program2D program, std::uint8_t features);

    // Records one shadow of a box.
    void addBoxShadow(const BoxInstance2D::Part& part, const Box2D::Shadow& shadow, float margin, const DrawOrder2D& order, float standingY);
    [[nodiscard]] static std::span<const Input> getPairedInputs(Program2D program) noexcept;
    [[nodiscard]] Targets describeTargets(std::uint8_t blend, PassTarget2D target, const PassLayout2D& layout, bool premultiplied) const;

    // Makes a pipeline of a program of a package with the layout of a program of the renderer and the colors of a pass target.
    [[nodiscard]] graphics::GpuObject<gpu::Device::Pipeline> makePipeline(const graphics::Shader& package, std::string_view programName, gpu::Device::Program made, Program2D program, std::uint8_t blend, PassTarget2D target, const PassLayout2D& layout, std::uint8_t features = 0);
};

} // namespace haylen::graphics2d
