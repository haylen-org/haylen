#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "2d/graphics/BlurDraw2D.hpp"
#include "2d/graphics/BlurPyramid2D.hpp"
#include "2d/graphics/Canvas2D.hpp"
#include "2d/graphics/DrawItem2D.hpp"
#include "2d/graphics/GpuInstance2D.hpp"
#include "2d/graphics/GraphImage2D.hpp"
#include "2d/graphics/GroupImage2D.hpp"
#include "2d/graphics/LitTargets2D.hpp"
#include "2d/graphics/PassLayout2D.hpp"
#include "2d/graphics/PassTarget2D.hpp"
#include "2d/graphics/Program2D.hpp"
#include "haylen/2d/graphics/Filter2D.hpp"
#include "haylen/2d/graphics/Glass2D.hpp"
#include "haylen/2d/graphics/PostProcess2D.hpp"
#include "haylen/2d/lighting/Light2D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/RenderGraph.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics {
class FrameTarget;
class TextureResource;
} // namespace haylen::graphics

namespace haylen::graphics2d {

struct BlendDraw2D;
struct Command2D;
struct GlassDraw2D;
struct MetaballDraw2D;
struct RendererState2D;
struct Shade2D;

// Turns the canvases recorded during a frame into passes of its render graph as the composer of the frame asks: it casts the shadow maps, orders and merges the draws, uploads the instance data, adds the passes of the metaball fields and the offscreen, light, post-processing and glass passes of each canvas, and adds the passes that draw each canvas over its destination. The images inside a canvas live in the graph, which lets canvases whose images do not overlap share them.
class FrameSubmitter2D final {
  public:
    FrameSubmitter2D(RendererState2D& rendererState, graphics::FrameComposer& frameComposer) : state(rendererState), composer(frameComposer) {}

    // Decides which images the canvases of the frame need, casts the shadows, merges the draws into commands and hands the composer the pixels of the shadow atlas.
    void prepare();

    // Writes the instances, vertices, indices and lights of the frame.
    void upload();

    // Adds the passes of the groups of the canvas of an entry of the composer and its own passes, before its destination draws it.
    void addOffscreenPasses(std::size_t entry);

    // Adds the passes that draw the world or screen canvas of an entry of the composer over its destination.
    void addCompositePasses(std::size_t entry, graphics::FrameTarget& target);

    // Forgets what the last frame recorded, which the next frame records again.
    void clearFrame() noexcept;

    // Whether a canvas of the screen holds glass, which reads what the screen drew under it.
    [[nodiscard]] bool readsScreen() const noexcept {
        return screenGlass;
    }

    // Returns the pixels of a pass that a clip rectangle of a canvas covers, those whose centers lie inside it.
    [[nodiscard]] static math::Rect2D getScissor(const Canvas2D& canvas, const math::Rect2D& clip, const math::Rect2D& passRect) noexcept;

  private:
    using Matrix = std::array<float, 16>;
    using Vector = std::array<float, 4>;

    static constexpr Matrix kIdentity{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F};

    // The uniform blocks of the programs of the renderer, laid out as their sources declare them under the std140 rules.
    struct VertexParams {
        Matrix viewProjection{};
        float premultiply = 0.0F;
        float padding = 0.0F;
        std::array<float, 2> viewport{};

        // Half a texel in the first two numbers, or for shapes the start and the size of the part of the texture that they show.
        std::array<float, 4> texels{};
        Vector tint{1.0F, 1.0F, 1.0F, 1.0F};
    };

    // The parameters of the fragment stage of a draw as the shader library reads them: the slopes along x, the slopes along y and the offsets of the first four edges of its fade, then of the next four, where the slots past the last edge cover every point, the tint that multiplies its result, the count of its edges and the form of its texture.
    struct DrawParams {
        Vector x{};
        Vector y{};
        Vector offset{1.0F, 1.0F, 1.0F, 1.0F};
        Vector moreX{};
        Vector moreY{};
        Vector moreOffset{1.0F, 1.0F, 1.0F, 1.0F};
        Vector tint{1.0F, 1.0F, 1.0F, 1.0F};
        float fadeCount = 0.0F;
        float textureForm = 0.0F;
        std::array<float, 2> padding{};
    };

    // The form of the texture of a draw, which tells the lookups of the shader library what to do: a texture with the filter `PixelArt`, whose texels they keep flat inside, a texture with mip levels, or the several textures of a batch, whose lookups pick a level, a texture of a single level, which they read without slopes, and the white texture, whose texels are all 1.
    enum class TextureForm : std::uint8_t {
        PixelArt,
        Levels,
        SingleLevel,
        White,
    };

    struct LitParams {
        Vector surface{};
        Vector info{};
    };

    struct LightParams {
        Matrix viewProjection{};
    };

    struct CompositeParams {
        Vector tint{};
        Vector fade{};
        Vector grading{};
        Vector vignette{};
        Vector flags{};
        Vector view{};
        Vector shape{};
        Vector visionRed{};
        Vector visionGreen{};
        Vector visionBlue{};
        Vector grain{};
        Vector tone{};
    };

    // The step between the taps of a blur or half a texel of the image that shrinks, and the threshold of a shrink, which is negative when it keeps every color.
    struct FilterParams {
        Vector taps{};
        Vector weights{};
    };

    struct TurnParams {
        Vector turn{};
    };

    struct BlendVertexParams {
        Matrix viewProjection{};
        Vector placement{};
        Vector columns{};
        Vector from{};
        Vector to{};
        float premultiply = 0.0F;
        std::array<float, 3> padding{};
    };

    // The rows of a color matrix and its offsets, as the programs that grade colors read them.
    struct GradeParams {
        Vector red{};
        Vector green{};
        Vector blue{};
        Vector alpha{};
        Vector offset{};
    };

    struct BlendFragmentParams {
        Vector settings{};
        Vector shape{};
        Vector color{};
        Vector image{};
        Vector fade{};
        GradeParams grade{};
    };

    struct BackdropVertexParams {
        Matrix viewProjection{};
        Vector placement{};
        Vector columns{};
        Vector from{};
        Vector to{};
    };

    struct BackdropFragmentParams {
        Vector settings{};
        GradeParams grade{};
    };

    // The vertex block of metaballs, which place one quad over an area and take its units to the place of their field in its image.
    struct MetaballVertexParams {
        Matrix viewProjection{};
        Vector area{};
        Vector fieldX{};
        Vector fieldY{};
    };

    // The vertex block of distance fields, which place one quad over an area.
    struct FieldVertexParams {
        Matrix viewProjection{};
        Vector area{};
        Vector field{};
    };

    struct MetaballFragmentParams {
        Vector fill{};
        Vector outlineColor{};
        Vector levels{};
    };

    struct FieldFragmentParams {
        Vector fill{};
        Vector outlineColor{};
        Vector glowColor{};
        Vector shadowColor{};
        Vector sizes{};
        Vector light{};
        Vector area{};
    };

    struct GlassParams {
        Vector look{};
        Vector tint{};
        Vector rim{};
        GradeParams grade{};
    };

    // What the glass program reads for the triangles of a polygon besides the parameters of every glass: the length its edge fades over, the width of its border, half its shorter side and its turn, and the colors of its fill and its border.
    struct PolygonGlassParams {
        Vector form{};
        Vector fill{};
        Vector border{};
    };

    // The passes of a composite: the whole image, the image before bloom and blur, the rest of it, and the tones of an image that its materials finished.
    enum class Stage : std::uint8_t {
        Whole,
        First,
        Finish,
        Tones,
    };

    // The composite of a lit canvas without post-processing grades nothing.
    static const PostProcess2D kNoPostProcess;

    // The grain repeats its pattern after this many frames, which keeps the seed of its noise exact as a float.
    static constexpr std::uint64_t kGrainFrames = 1024;

    // The image bends along the slope of the coverage of its distortion draws blurred by a Gaussian whose deviation is this share of the bend distance, which keeps the slope of the bend below 1, so the image never folds into copies of itself.
    static constexpr float kBendDeviation = 0.6F;

    // What a draw leaves of the red, green and blue under it in the view of overdraw, so one layer looks pale yellow, four orange, eight red and sixteen dark red.
    static constexpr math::Color kCountColor{0.95F, 0.8F, 0.55F, 1.0F};

    // The narrowest falloff of a vignette, in shares of the way to a corner, since a falloff without a width has no value at its edge.
    static constexpr float kSharpestVignette = 0.0001F;

    // A blur shrinks the image until its radius spans at most this many texels.
    static constexpr float kBlurReach = 4.0F;

    // The slope of the falloff of the engine changes by at most 12 parts in the square of its radius from one pixel to the next, so a light of this radius in pixels, for each unit of its intensity, strays less than a quarter of a step of 8 bits when its map has half the size.
    static constexpr float kSoftLightPixels = 128.0F;

    // The light mask and the layer of the pixels of a lit canvas where no draw covers more than half, which the lights reach as they reach a draw with them.
    static constexpr std::uint8_t kBackgroundLightMask = 1;
    static constexpr int kBackgroundLayer = 0;

    // A run of commands of a canvas, with the kind of the pass they draw into and the pixels of it that the canvas covers.
    struct Draws {
        std::size_t begin = 0;
        std::size_t end = 0;
        PassTarget2D pass = PassTarget2D::Offscreen;
        math::Rect2D rect{};

        // Whether each draw counts in the pixels it covers instead of drawing its picture, for the view of overdraw.
        bool counts = false;
    };

    static constexpr Vector kWholeImage{0.0F, 0.0F, 1.0F, 1.0F};

    // Where an image blend draws, with the parts of its two images that it shows there, each its corner in the first two numbers and its size in the others, as shares of its image.
    struct BlendQuad {
        math::Vec2 origin{};
        math::Vec2 rows{};
        math::Vec2 columns{};
        Vector from = kWholeImage;
        Vector to = kWholeImage;
    };

    // What a draw binds of a texture or of an image of the graph.
    struct BoundImage {
        gpu::Device::Image image{};
        gpu::Device::Sampler sampler{};
        math::Vec2 size{};
        TextureForm form = TextureForm::SingleLevel;
    };

    // The images that a stage of the composite reads, where the ones it leaves out are null.
    struct CompositeImages {
        const GraphImage2D* image = nullptr;
        const GraphImage2D* light = nullptr;
        const GraphImage2D* emission = nullptr;
        const GraphImage2D* distortion = nullptr;
        const GraphImage2D* bloom = nullptr;
    };

    // A pass of the filter program: the image it reads, the variant that copies, shrinks or blurs it with its values, how it samples it, the pixels it writes when it keeps to a region, and the viewport when it covers a part of the image.
    struct FilterDraw {
        GraphImage2D source{};
        std::uint8_t features = 0;
        FilterParams params{};
        graphics::Texture::Filter sampling = graphics::Texture::Filter::Linear;
        std::optional<math::Rect2D> region{};
        std::optional<math::Rect2D> viewport{};
        PassLayout2D layout{};
    };

    // A blur over a radius that changes from pixel to pixel: the image of its map, the placement that takes the shares of the area of the map to the pixels of the image it blurs, and the pixels that a bounded blur keeps to.
    struct ProgressiveBlur {
        const BlurDraw2D& blur;
        const graphics::TextureResource* map = nullptr;
        math::Transform2D placement{};
        std::optional<BlurPyramid2D::Box> box{};
    };

    // The pass that mixes the sizes of a progressive blur: the image as it is, the atlas of the sizes, the image of the map when it has one, and the pixels it writes when it keeps to a region.
    struct ProgressiveDraw {
        GraphImage2D sharp{};
        GraphImage2D atlas{};
        const graphics::TextureResource* map = nullptr;
        BlurPyramid2D::Params params{};
        std::optional<math::Rect2D> region{};
        PassLayout2D layout{};
    };

    // The images that a blur shrinks into, a pair at half the size and a pair at each smaller size the radius reaches.
    using BlurChain = std::array<std::array<GraphImage2D, 2>, BlurPyramid2D::kLevels>;

    // Returns the matrix that places a point through the transform before the matrix takes it.
    [[nodiscard]] static Matrix transformed(const Matrix& matrix, const math::Transform2D& transform) noexcept;
    [[nodiscard]] static Matrix projection(const math::Transform2D& view, math::Vec2 viewSize) noexcept;
    [[nodiscard]] static Matrix projection(const Canvas2D& canvas) noexcept;
    [[nodiscard]] static bool isInstanced(const DrawItem2D& item) noexcept;

    // Returns the pixels of a pass that the corners of an area of a canvas cover, the ones whose centers lie inside it, or every pixel the area touches.
    [[nodiscard]] static math::Rect2D getPixels(const Canvas2D& canvas, const std::array<math::Vec2, 4>& corners, const math::Rect2D& passRect, bool touched) noexcept;

    // Returns the whole pixels that an area touches.
    [[nodiscard]] static math::Rect2D getTouched(const math::Rect2D& area) noexcept;

    void prepareTargets();

    // Tells whether every draw of a lit canvas takes the lights as its background does: without a material, a normal map, emission or unshaded colors, and with a light mask and a layer that every light of the canvas reaches or misses as it does the background.
    [[nodiscard]] bool takesLightsAlike(const Canvas2D& canvas) const;

    // Tells whether a draw of the canvas is unshaded or shines by itself.
    [[nodiscard]] bool hasEmission(const Canvas2D& canvas) const;
    void castShadows();
    void buildCommands();
    void append(const DrawItem2D& item);
    void placePolygon(GlassDraw2D& draw);
    void appendCanvas(const std::vector<std::uint32_t>& order, bool distortion, std::uint32_t& expected, bool& inOrder);
    void writeInstances(std::span<const GpuInstance2D> data, std::size_t offset);
    void writeBuffer(graphics::GpuObject<gpu::Device::Buffer>& buffer, std::size_t& capacity, std::span<const std::byte> data, std::size_t elementSize, bool indexBuffer);

    // Applies the values of a uniform block of the applied pipeline.
    template <typename Block> void applyBlock(int slot, const Block& block);

    [[nodiscard]] graphics::RenderGraph& getGraph() const noexcept;
    [[nodiscard]] GraphImage2D createImage(std::string_view name, math::Vec2 size, gpu::Device::PixelFormat format);
    [[nodiscard]] GraphImage2D importTarget(std::string_view name, const graphics::RenderTarget& target);

    // Adds a pass that draws over the image, which then names the version that the pass draws.
    graphics::RenderGraph::Pass addPass(std::string_view name, GraphImage2D& image, const graphics::RenderGraph::Attachment& attachment, graphics::RenderGraph::Execute execute);

    // Finds what each group from the first one up to the canvas that holds them draws and shows, and returns how many levels they stand in.
    [[nodiscard]] std::size_t measureGroups(std::size_t firstGroup, std::size_t canvasIndex);

    // Finds the sizes and the reach of the blurs of a group.
    static void measureBlurs(const Canvas2D& canvas, GroupImage2D& image) noexcept;

    // Lets the groups inside the groups that nothing shows draw nothing.
    void hideGroups(std::size_t firstGroup, std::size_t canvasIndex) noexcept;

    // Gives a group with a blur the part of its pass that its image holds, and the size of an image for it alone.
    static void holdGroup(Canvas2D& canvas, GroupImage2D& image) noexcept;

    // Finds the part of its images that the composite of a group shows, and returns the level of a canvas that draws it, which is 0 for every other command.
    [[nodiscard]] std::size_t showGroup(const Canvas2D& canvas, const Command2D& command);

    // Adds the passes of the groups of a level that show a pixel: the ones that need their whole pass alone, the ones that blur alike beside each other with the room of the blur between them, and the others beside each other in the images of the atlas.
    void addGroups(std::size_t firstGroup, std::size_t end, std::size_t level);
    void placeGroups();
    void addAtlases();
    void addBlurredGroups();

    // Whether nothing that a group draws reaches the edge of its pass.
    [[nodiscard]] static bool liesInside(const GroupImage2D& image) noexcept;

    // Whether the blurs of the filters of two groups take the same steps, so one image blurs both.
    [[nodiscard]] bool blursAlike(std::size_t lhs, std::size_t rhs) const noexcept;

    // Places groups that blur alike on the pages of the atlas, no two of them within the reach of the blur of each other.
    void placeBlurredGroups(std::span<const std::size_t> alike);

    // Renders the groups that share the first page into one image, blurs all of them at once and returns how many they are.
    std::size_t addBlurredPage(std::span<const std::size_t> groups);
    [[nodiscard]] GroupImage2D& getGroupImage(const Canvas2D& canvas) const noexcept;

    // Returns the image that a render target canvas or the canvas of a group draws into.
    [[nodiscard]] GraphImage2D makeDestination(const Canvas2D& canvas);
    void addMipmaps(const Canvas2D& canvas, const GraphImage2D& image);

    // Starts the draws of a pass of the graph, whose pipelines take the layout, and counts the pass of the device that it opens.
    void beginDraws(const PassLayout2D& layout);

    void addFields(const Canvas2D& canvas);
    void placeFields(const Canvas2D& canvas);
    [[nodiscard]] math::Vec2 getFieldSize(const Canvas2D& canvas) const;
    [[nodiscard]] static math::Transform2D getFieldView(const Canvas2D& canvas, const MetaballDraw2D& draw, math::Vec2 whole) noexcept;
    void drawFields(const Canvas2D& canvas, std::size_t first, std::size_t page);

    // Add the offscreen passes of a canvas and return the image of its render target, which only a render target canvas has. The clear colors of color images are premultiplied by their alpha, like everything drawn into them.
    GraphImage2D addCanvas(Canvas2D& canvas);
    GraphImage2D addPlainCanvas(const Canvas2D& canvas);
    GraphImage2D addCompositedCanvas(Canvas2D& canvas);

    // Adds the passes of a run of commands over the image, the first of which begins as the attachment says.
    void addCommands(const Canvas2D& canvas, const Draws& draws, GraphImage2D& image, const graphics::RenderGraph::Attachment& attachment);
    void addDraws(const Canvas2D& canvas, const Draws& draws, GraphImage2D& image, const graphics::RenderGraph::Attachment& attachment);

    // Takes the opaque rectangles that cover the whole image out of the start of a run of commands and returns the color of the last one, which the image then starts with instead of a clear, a draw over every pixel and all that lies under it.
    [[nodiscard]] std::optional<math::Color> takeCover(const Canvas2D& canvas, Draws& draws, math::Vec2 size);
    [[nodiscard]] bool coversWhole(const Canvas2D& canvas, const Command2D& command, const Draws& draws, math::Vec2 size) const;
    void addLitDraws(const Canvas2D& canvas, const Draws& draws, LitTargets2D& targets, math::Color clear);
    [[nodiscard]] graphics::RenderGraph::Execute makeDraws(const Canvas2D& canvas, const Draws& draws, const PassLayout2D& layout);
    void readImages(graphics::RenderGraph::Pass pass, const Canvas2D& canvas, const Draws& draws);

    [[nodiscard]] bool hasSoftLights(const Canvas2D& canvas, math::Vec2 size) const;
    void addLights(const Canvas2D& canvas, LitTargets2D& targets);
    void drawLights(const Canvas2D& canvas);
    [[nodiscard]] const graphics::TextureResource& getLightShape(const lighting2d::Light2D& light) const;

    void addPostChain(Canvas2D& canvas, LitTargets2D& targets);
    void addComposite(const Canvas2D& canvas, Stage stage, GraphImage2D& destination);
    void readComposite(graphics::RenderGraph::Pass pass, const Canvas2D& canvas, Stage stage);

    // Adds the pass that draws the finished image of a composited canvas over the destination: the composite, or the last post-processing material over the image before it, for which the final stage is nothing.
    void addFinal(const Canvas2D& canvas, PassTarget2D kind, GraphImage2D& destination, const graphics::RenderGraph::Attachment& attachment);
    [[nodiscard]] static std::optional<Stage> getFinalStage(const Canvas2D& canvas) noexcept;
    void drawFinal(const Canvas2D& canvas, PassTarget2D pass);
    void composite(const Canvas2D& canvas, PassTarget2D pass, Stage stage);
    [[nodiscard]] static std::uint8_t getCompositeFeatures(Stage stage, bool effects, bool lookup, bool finishes, std::uint8_t tones) noexcept;
    [[nodiscard]] const GraphImage2D& getCompositeImage(const Canvas2D& canvas, Stage stage) const;
    [[nodiscard]] CompositeImages getCompositeImages(const Canvas2D& canvas, Stage stage) const;

    // Draws the source into the destination with the filter program, which shrinks it to half its size, keeping what passes the threshold when it is not negative, or blurs it along the step in texels of the source. A pass without a region clears the whole destination, and one with a region writes only its pixels, around which the destination loads as `load` says: cleared to transparent, kept, or discarded when nothing reads outside the region.
    void addFilter(const GraphImage2D& source, GraphImage2D& destination, float threshold, math::Vec2 step, const std::optional<math::Rect2D>& region, gpu::Device::Load load);
    void addCopy(const GraphImage2D& source, GraphImage2D& destination, const std::optional<math::Rect2D>& region = std::nullopt, gpu::Device::Load load = gpu::Device::Load::DontCare);
    void addFilterPass(std::string_view name, FilterDraw draw, GraphImage2D& destination, gpu::Device::Load load);
    void drawFilter(const FilterDraw& draw);
    [[nodiscard]] static FilterDraw makeFilter(const GraphImage2D& source, math::Vec2 target, float threshold, math::Vec2 step) noexcept;

    // Blurs the image over the radius in its pixels and returns the result, at half its size, through the smaller sizes the radius needs, keeping to what the regions of the image need when it has any, with each size loading as `load` says around them.
    [[nodiscard]] GraphImage2D addBlur(const GraphImage2D& image, float threshold, float radius, std::span<const math::Rect2D> regions = {}, gpu::Device::Load load = gpu::Device::Load::DontCare);

    // One pass over an image of the chain of a blur, for which every region reaches out by the margin.
    struct BlurStep {
        const GraphImage2D& source;
        GraphImage2D& destination;
        float threshold = -1.0F;
        math::Vec2 step{};
        std::size_t size = 0;
    };
    void addBlurStep(const BlurStep& step, const BlurChain& chain, std::span<const math::Rect2D> regions, float margin, gpu::Device::Load load);
    [[nodiscard]] BlurChain createChain(const GraphImage2D& image, std::size_t levels);

    // Blurs the image progressively into the result, which has its size. It writes only the region of the result when it has one, around which every image loads as `load` says.
    void addProgressiveBlur(const ProgressiveBlur& progressive, const GraphImage2D& image, GraphImage2D& result, const std::optional<math::Rect2D>& region = std::nullopt, gpu::Device::Load load = gpu::Device::Load::DontCare);

    // Draws the blurred sizes of the image into an atlas side by side, each one blurred along y from the second image of its pair.
    [[nodiscard]] GraphImage2D addBlurAtlas(const GraphImage2D& image, const BlurChain& chain, std::size_t levels, const std::optional<math::Rect2D>& around);
    void drawProgressive(const ProgressiveDraw& draw);

    // Returns the transform from the units of a canvas to the pixels of the image of its pass.
    [[nodiscard]] static math::Transform2D getPlacement(const Canvas2D& canvas, const math::Rect2D& passRect) noexcept;

    // Returns the pixels that the upright box around an area covers, whose shares the placement takes to pixels, rounded to whole ones.
    [[nodiscard]] static math::Rect2D getAreaPixels(const math::Transform2D& placement) noexcept;

    // Blurs the image of a group that takes one of its own, and the image that groups with the same blur share, over the pixels their draws cover.
    void addGroupBlurs(const Canvas2D& canvas, const GraphImage2D& image);
    void addSharedBlurs(std::span<const std::size_t> groups, const GraphImage2D& image);

    // Returns the pixels of its image that the draws of a group cover.
    [[nodiscard]] static math::Rect2D getHeldPixels(const GroupImage2D& group) noexcept;
    [[nodiscard]] GraphImage2D addProgressiveGroupBlur(const Canvas2D& canvas, const GraphImage2D& image, const std::optional<math::Rect2D>& region);
    [[nodiscard]] math::Rect2D getDrawnPixels(const Canvas2D& canvas, const math::Rect2D& passRect) const;

    // Return the image, the blur or the blur of the shadow of the group that an image blend reads and the shape of its mask, or null for a blend that reads a texture there.
    [[nodiscard]] const GraphImage2D* findGroupImage(const BlendDraw2D& draw) const noexcept;
    [[nodiscard]] const GraphImage2D* findShape(const BlendDraw2D& draw) const noexcept;
    [[nodiscard]] BoundImage getBlendImage(const GraphImage2D* group, const graphics::Texture& texture) const;

    // Whether a command composites a group, and how many pixels the draw moves the image of that group.
    [[nodiscard]] bool drawsGroup(const Command2D& command) const noexcept;
    // Where the pixel 0, 0 of the whole pass of a canvas lies in the image that it draws into, which holds only a part of the pass for a group that needs no more.
    [[nodiscard]] static math::Vec2 getPassStart(const Canvas2D& canvas, const math::Rect2D& passRect) noexcept;
    [[nodiscard]] math::Vec2 getGroupOffset(const Canvas2D& canvas, const BlendDraw2D& draw) const noexcept;

    // Whether a command draws anything of its group, which holds for every command that composites none.
    [[nodiscard]] bool showsGroup(const Command2D& command) const noexcept;
    [[nodiscard]] BlendQuad getBlendQuad(const BlendDraw2D& draw) const noexcept;

    // Returns the part of the image of a group that holds the pixels of its pass.
    [[nodiscard]] static Vector getGroupArea(const GroupImage2D& group, const math::Rect2D& pixels) noexcept;
    [[nodiscard]] BoundImage getBoundImage(const graphics::TextureResource& texture) const;
    [[nodiscard]] BoundImage getBoundImage(const GraphImage2D& image) const;
    [[nodiscard]] static GradeParams getGradeParams(const Filter2D::ColorMatrix& matrix) noexcept;
    [[nodiscard]] static Filter2D::ColorMatrix getGlassGrade(const Glass2D& glass) noexcept;

    // Returns how many times a blur of the radius halves its image after the first half size, until the radius spans at most `kBlurReach` texels.
    [[nodiscard]] static std::size_t getBlurLevel(int width, int height, float radius) noexcept;

    // Returns the texels of a size of the chain that a region of the image covers, the ones it touches.
    [[nodiscard]] static std::optional<math::Rect2D> getChainRegion(const std::optional<math::Rect2D>& region, const BlurChain& chain, std::size_t index) noexcept;
    void drawPostMaterial(std::size_t shadeIndex, const GraphImage2D& image, PassTarget2D pass);

    [[nodiscard]] math::Rect2D getClipScissor(const Canvas2D& canvas, std::uint32_t clip, const math::Rect2D& passRect) const noexcept;
    [[nodiscard]] bool showsPixels(const Canvas2D& canvas, std::uint32_t clip, const math::Rect2D& passRect) const noexcept;
    void applyClip(const Canvas2D& canvas, std::uint32_t clip, const math::Rect2D& passRect);

    void drawCommands(const Canvas2D& canvas, const Draws& draws);
    [[nodiscard]] bool countsDraws(const Canvas2D& canvas) const noexcept;
    void addCounts(const Canvas2D& canvas, PassTarget2D kind, GraphImage2D& image);
    void countGroup(std::optional<std::size_t> image, const Draws& draws);
    [[nodiscard]] static std::uint8_t getBlend(const Command2D& command, const Draws& draws) noexcept;
    [[nodiscard]] std::uint8_t getFeatures(const Command2D& command, PassTarget2D pass, TextureForm form) const noexcept;
    [[nodiscard]] static bool takesSmall(const Command2D& command, bool solid) noexcept;
    [[nodiscard]] BoundImage getWhite() const;

    // Returns how many records of the instance stream each instance of a command reads.
    [[nodiscard]] static std::size_t getStride(const Command2D& command) noexcept;
    [[nodiscard]] gpu::Device::Bindings makeBindings(const Command2D& command, const Shade2D& shade, PassTarget2D pass);
    void drawImageBlend(const Command2D& command, const Matrix& matrix, bool counts);
    void drawBackdrop(const Canvas2D& canvas, const Command2D& command, const Matrix& matrix, const math::Rect2D& passRect);
    void drawGlass(const Canvas2D& canvas, const Command2D& command, const Matrix& matrix, const Draws& draws);

    // Finds the glasses whose images one end of the pass of their destination makes: the glass of the first command and every later one where nothing drawn since then reaches what it reads and whose pixels no glass before it reads. Each one takes the pixels it reads. Returns the last command of a glass that reads a pixel, or nothing when none does.
    [[nodiscard]] std::optional<std::size_t> joinGlasses(const Canvas2D& canvas, std::size_t first, const Draws& draws, const GraphImage2D& image);

    // Finds the groups that mix with what lies below whose pixels one copy holds: the group of the first command and every later one until a draw since then reaches the pixels of the next. Returns the box of those pixels.
    [[nodiscard]] math::Rect2D joinBackdrops(const Canvas2D& canvas, std::size_t first, const Draws& draws);

    // Adds the passes that render what lies behind the glasses from the first command up to the last from what the destination holds.
    void addGlasses(const Canvas2D& canvas, std::size_t first, std::size_t last, const math::Rect2D& passRect, const GraphImage2D& image);

    // Returns the glass of a command, or null for any other command and for a glass that reads no pixel.
    [[nodiscard]] GlassDraw2D* findReadingGlass(std::size_t index) const noexcept;
    void blurGlasses(std::size_t first, std::size_t last, const GraphImage2D& image);

    // Renders what lies behind a glass with a progressive blur, writing only the pixels the glass reads, around which the image behind loads as `load` says.
    void addProgressiveGlass(const Canvas2D& canvas, const GlassDraw2D& draw, const math::Rect2D& passRect, const GraphImage2D& image, GraphImage2D& behind, gpu::Device::Load load);

    // Returns the pixels of the destination whose colors the image behind a glass takes: the pixels it reads and the margin that its blur reaches around them.
    [[nodiscard]] static math::Rect2D getGlassSource(const math::Rect2D& read, const GlassDraw2D& draw, const GraphImage2D& image) noexcept;

    // Returns the pixels of the pass that the draws of a command may change, or nothing when it cannot tell, such as for effects that reach past the quads of their sprites.
    [[nodiscard]] std::optional<math::Rect2D> getCommandPixels(const Canvas2D& canvas, const Command2D& command, const math::Rect2D& passRect) const;
    [[nodiscard]] std::optional<math::Rect2D> getCommandBounds(const Command2D& command) const;
    void drawMetaball(const Canvas2D& canvas, const Command2D& command, const Matrix& matrix, bool counts);
    void drawDistanceField(const Command2D& command, const Matrix& matrix);

    // Applies the vertex block of a draw, whose texture has a size in texels.
    void applyUniforms(const Matrix& matrix, graphics::BlendMode::Type blend, math::Vec2 viewport, const std::array<float, 4>& texels, math::Color tint = math::Color::white());
    [[nodiscard]] static std::array<float, 4> getHalfTexel(math::Vec2 textureSize) noexcept;

    // What the vertex stage of a command reads of its texture.
    [[nodiscard]] std::array<float, 4> getTexels(const Command2D& command, math::Vec2 textureSize) const noexcept;
    void applyTurn();

    // Applies the edges of a fade of the frame, or of none for 0, taken to the coordinates of the draw through its transform, the form of its texture and its tint.
    void applyDraw(std::uint32_t fade, const math::Transform2D& transform, TextureForm form, math::Color tint = math::Color::white());
    [[nodiscard]] TextureForm getTextureForm(const graphics::TextureResource& texture, bool several = false) const noexcept;

    // Applies the uniforms of how a command is shaded: the lighting of lit passes, with how its blend covers the emission, the surface and the info, and the values of its material.
    void applyShade(const Shade2D& shade, PassTarget2D pass, Program2D program, graphics::BlendMode::Type blend);

    // Binds the textures of a batch program without a material, every one with the sampler of the first.
    void bindBatch(gpu::Device::Bindings& bindings, const Shade2D& shade, const graphics::TextureResource& texture, PassTarget2D pass);

    // Binds the textures and samplers of a material program, where slot 0 takes the texture of the draw and the slots of the textures of a batch take the others.
    void bindMaterial(gpu::Device::Bindings& bindings, const Shade2D& shade, const BoundImage& texture, PassTarget2D pass, Program2D program);

    // Returns the image a slot of a material program takes: a texture of the material, a texture of the batch, the texture of the draw for slot 0 or white.
    [[nodiscard]] BoundImage getMaterialImage(const Shade2D& shade, const BoundImage& texture, Program2D program, int slot) const;

    RendererState2D& state;
    graphics::FrameComposer& composer;
    bool screenGlass = false;

    // The captures, and 0 for the screen, that a canvas of the frame already began the view of overdraw in, which starts from white.
    std::vector<std::size_t> countedCaptures;
    std::size_t instanceCursor = 0;
    std::size_t splatBase = 0;
    std::size_t glassBase = 0;
    // The instances of the draws as the frame uploaded them, in the order of the commands.
    std::span<const GpuInstance2D> uploaded;
    std::size_t commandFloor = 0;
    bool identity = true;
    PassLayout2D passLayout{};

    // What the functions of the passes of the frame draw, which they name by their places.
    std::vector<FilterDraw> filterDraws;
    std::vector<ProgressiveDraw> progressiveDraws;

    // The pixels of the shadow atlas that the shadowed lights of the frame cast, which reach the GPU with the dynamic textures.
    std::optional<gpu::Device::ImageWrite> shadowWrite;
};

} // namespace haylen::graphics2d
