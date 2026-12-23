#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "2d/graphics/BlurDraw2D.hpp"
#include "2d/graphics/BlurPyramid2D.hpp"
#include "2d/graphics/Canvas.hpp"
#include "2d/graphics/DrawItem.hpp"
#include "2d/graphics/GpuInstance.hpp"
#include "2d/graphics/LitTargets.hpp"
#include "2d/graphics/PassLayout2D.hpp"
#include "2d/graphics/PassTarget2D.hpp"
#include "2d/graphics/Program.hpp"
#include "haylen/2d/graphics/Filter2D.hpp"
#include "haylen/2d/graphics/Glass.hpp"
#include "haylen/2d/graphics/PostProcess.hpp"
#include "haylen/2d/lighting/Light.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/FramePass.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics {
class TextureResource;
} // namespace haylen::graphics

namespace haylen::graphics2d {

struct BlendDraw;
struct Command;
struct GlassDraw;
struct GroupTargets;
struct RendererState;
struct Shade;

// Turns the canvases recorded during a frame into GPU passes as the composer of the frame asks: it casts the shadow maps, orders and merges the draws, uploads the instance data, renders the metaball fields and the offscreen, light, post-processing and glass passes of each canvas, and draws each canvas into the pass of its destination.
class FrameSubmitter final {
  public:
    FrameSubmitter(RendererState& rendererState, graphics::FrameComposer& frameComposer) : state(rendererState), composer(frameComposer) {}

    // Makes every render target of the frame before the first pass, casts the shadows, merges the draws into commands and hands the composer the pixels of the shadow atlas.
    void prepare();

    // Writes the instances, vertices, indices and lights of the frame.
    void upload();

    // Renders the passes of the groups of the canvas of an entry of the composer and its own passes, before its destination draws it.
    void renderOffscreen(std::size_t entry);

    // Draws the world or screen canvas of an entry of the composer into the pass of its destination.
    void composite(std::size_t entry, const graphics::FramePass& pass);

    // Forgets what the last frame recorded, which the next frame records again.
    void clearFrame() noexcept;

    // Whether a canvas of the screen holds glass, which reads what the screen drew under it.
    [[nodiscard]] bool readsScreen() const noexcept {
        return screenGlass;
    }

    // Returns the pixels of a pass that a clip rectangle of a canvas covers, those whose centers lie inside it.
    [[nodiscard]] static math::Rect2D getScissor(const Canvas& canvas, const math::Rect2D& clip, const math::Rect2D& passRect) noexcept;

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

    // The form of the texture of a draw, which lets the lookups of the shader library skip work: a texture with mip levels, or the several textures of a batch, whose lookups pick a level, a texture of a single level, which they read without slopes, and the white texture, whose texels are all 1.
    enum class TextureForm : std::uint8_t {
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

    struct FilterParams {
        Vector settings{};
        Vector offset{};
    };

    struct TurnParams {
        Vector turn{};
    };

    struct BlendVertexParams {
        Matrix viewProjection{};
        Vector placement{};
        Vector columns{};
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
    };

    struct BackdropFragmentParams {
        Vector settings{};
        GradeParams grade{};
    };

    // The vertex block of metaballs and distance fields, which place one quad over an area.
    struct MetaballVertexParams {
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

    // What the glass program reads for the triangles of a polygon after the parameters of every glass: the length its edge fades over, the width of its border, half its shorter side and its turn, and the colors of its fill and its border.
    struct PolygonGlassParams {
        GlassParams glass{};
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
    static const PostProcess kNoPostProcess;

    // The grain repeats its pattern after this many frames, which keeps the seed of its noise exact as a float.
    static constexpr std::uint64_t kGrainFrames = 1024;

    // The image bends along the slope of the coverage of its distortion draws blurred by a Gaussian whose deviation is this share of the bend distance, which keeps the slope of the bend below 1, so the image never folds into copies of itself.
    static constexpr float kBendDeviation = 0.6F;

    // A blur shrinks the image until its radius spans at most this many texels.
    static constexpr float kBlurReach = 4.0F;

    // The light mask and the layer of the pixels of a lit canvas where no draw covers more than half, which the lights reach as they reach a draw with them.
    static constexpr std::uint8_t kBackgroundLightMask = 1;
    static constexpr int kBackgroundLayer = 0;

    // What a progressive blur reads and writes: the image, the chain it shrinks and blurs it in, the atlas it gathers its sizes in and the image it draws, which has the size of the first.
    struct ProgressiveTargets {
        const graphics::RenderTarget& image;
        std::vector<std::array<graphics::RenderTarget, 2>>& chain;
        graphics::RenderTarget& atlas;
        const graphics::RenderTarget& result;
    };

    // Returns the matrix that places a point through the transform before the matrix takes it.
    [[nodiscard]] static Matrix transformed(const Matrix& matrix, const math::Transform2D& transform) noexcept;
    [[nodiscard]] static Matrix projection(const math::Transform2D& view, math::Vec2 viewSize) noexcept;
    [[nodiscard]] static bool isInstanced(const DrawItem& item) noexcept;

    // Returns the pixels of a pass that the corners of an area of a canvas cover, the ones whose centers lie inside it, or every pixel the area touches.
    [[nodiscard]] static math::Rect2D getPixels(const Canvas& canvas, const std::array<math::Vec2, 4>& corners, const math::Rect2D& passRect, bool touched) noexcept;

    void prepareTargets();

    // Tells whether every draw of a lit canvas takes the lights as its background does: without a material, a normal map, emission or unshaded colors, and with a light mask and a layer that every light of the canvas reaches or misses as it does the background.
    [[nodiscard]] bool takesLightsAlike(const Canvas& canvas) const;
    LitTargets& getLitTargets(std::size_t index, math::Vec2 size, const Canvas& canvas);

    // Gives the glass draws of the canvas the images of glass of the size of its destination, and returns whether the canvas draws on the screen, whose image the glass reads.
    bool prepareGlass(const Canvas& canvas, std::size_t& glassTargetsUsed);
    [[nodiscard]] math::Vec2 getDestinationSize(const Canvas& canvas) const;
    const graphics::RenderTarget& getField(std::size_t index, math::Vec2 size);
    void castShadows();
    void buildCommands();
    void append(const DrawItem& item);
    void placePolygon(GlassDraw& draw);
    void appendCanvas(const std::vector<std::uint32_t>& order, bool distortion, std::uint32_t& expected, bool& inOrder);
    void writeInstances(std::span<const GpuInstance> data, std::size_t offset);
    void writeBuffer(graphics::GpuObject<gpu::Device::Buffer>& buffer, std::size_t& capacity, std::span<const std::byte> data, std::size_t elementSize, bool indexBuffer);

    // Applies the values of a uniform block of the applied pipeline.
    template <typename Block> void applyBlock(int slot, const Block& block);

    void renderFields(const Canvas& canvas);
    void renderCanvasOffscreen(Canvas& canvas);
    void renderLights(const Canvas& canvas, const LitTargets& targets);
    [[nodiscard]] const graphics::TextureResource& getLightShape(const lighting2d::Light& light) const;
    void renderPostChain(Canvas& canvas, LitTargets& targets);
    // Draws the finished image of a composited canvas into the pass: the composite, or the last post-processing material over the image before it.
    void drawFinal(const Canvas& canvas, PassTarget2D pass);

    // The clear colors of color images are premultiplied by their alpha, like everything drawn into them.
    void beginOffscreenPass(const graphics::RenderTarget& renderTarget, std::optional<math::Color> clear);

    // Begins the pass and keeps the format and the sample count of its color, which the pipelines of its draws take.
    void openPass(const gpu::Device::PassDesc& desc, const PassLayout2D& layout);
    void beginLitPass(const LitTargets& targets, math::Color clear);
    void endPass();
    void composite(const Canvas& canvas, PassTarget2D pass, Stage stage);
    [[nodiscard]] const graphics::RenderTarget& getCompositeImage(const Canvas& canvas, Stage stage) const;

    // Draws the source into the target with the filter program, which shrinks it to half its size, keeping what passes the threshold when it is not negative, or blurs it along the step in texels of the source, writing only the pixels of the region of the target when it has one, around which the target loads as `load` says.
    void filter(const graphics::RenderTarget& source, const graphics::RenderTarget& destination, float threshold, math::Vec2 step, const std::optional<math::Rect2D>& region = std::nullopt, gpu::Device::Load load = gpu::Device::Load::DontCare);
    void copy(const graphics::RenderTarget& source, const graphics::RenderTarget& destination, const std::optional<math::Rect2D>& region = std::nullopt, gpu::Device::Load load = gpu::Device::Load::DontCare);

    // Begins the pass of a filter, which clears the whole destination without a region, and around a region clears it to transparent, keeps it, or discards it when nothing reads outside the region.
    void beginFilterPass(const graphics::RenderTarget& destination, const std::optional<math::Rect2D>& region, gpu::Device::Load load);

    // Draws the source into the open pass with the filter program, within the region when it has one.
    void drawFilter(const graphics::RenderTarget& source, const FilterParams& params, graphics::Texture::Filter sampling, const std::optional<math::Rect2D>& region);
    [[nodiscard]] static FilterParams getFilterParams(const graphics::RenderTarget& source, float threshold, math::Vec2 step) noexcept;

    // Blurs the image over the radius in its pixels into the first target of the chain, at half its size, through the smaller sizes the radius needs, keeping to what the region of the image needs when it has one, with each target of the chain loading as `load` says around the region.
    void blurInto(const graphics::RenderTarget& image, std::vector<std::array<graphics::RenderTarget, 2>>& chain, float threshold, float radius, const std::optional<math::Rect2D>& region = std::nullopt, gpu::Device::Load load = gpu::Device::Load::DontCare);
    void growChain(std::vector<std::array<graphics::RenderTarget, 2>>& chain, std::size_t levels, int width, int height, gpu::Device::PixelFormat format);
    [[nodiscard]] graphics::RenderTarget createImage(int width, int height, graphics::Texture::Filter filter, gpu::Device::PixelFormat format);

    // Blurs the image over a radius that changes from pixel to pixel, where the placement takes the shares of the area of the map to its pixels and the box holds the pixels that a bounded blur keeps to. It writes only the region of the result when it has one, around which every image loads as `load` says.
    void blurProgressively(const BlurDraw2D& draw, const math::Transform2D& placement, const std::optional<BlurPyramid2D::Box>& box, const ProgressiveTargets& targets, const std::optional<math::Rect2D>& region, gpu::Device::Load load);

    // Draws the blurred sizes of the first images of a chain into the atlas side by side, each one blurred along y from its second image.
    void gatherSizes(const std::vector<std::array<graphics::RenderTarget, 2>>& chain, const graphics::RenderTarget& atlas, math::Vec2 size, std::size_t levels, const std::optional<math::Rect2D>& around);
    void drawProgressive(const BlurDraw2D& draw, const math::Transform2D& placement, const std::optional<BlurPyramid2D::Box>& box, const ProgressiveTargets& targets, std::size_t levels, const std::optional<math::Rect2D>& region);

    // Returns the transform from the units of a canvas to the pixels of the image of its pass.
    [[nodiscard]] static math::Transform2D getPlacement(const Canvas& canvas, const math::Rect2D& passRect) noexcept;

    // Returns the pixels that the upright box around an area covers, whose shares the placement takes to pixels, rounded to whole ones.
    [[nodiscard]] static math::Rect2D getAreaPixels(const math::Transform2D& placement) noexcept;

    // Blurs the image of a group whose filter blurs it or blurs its drop shadow, over the pixels its draws cover.
    void blurGroup(const Canvas& canvas);
    void blurGroupProgressively(const Canvas& canvas, GroupTargets& targets, const std::optional<math::Rect2D>& region);
    [[nodiscard]] std::optional<math::Rect2D> getDrawnPixels(const Canvas& canvas, const math::Rect2D& passRect) const;
    [[nodiscard]] const graphics::TextureResource& getGroupImage(const BlendDraw& draw) const;
    [[nodiscard]] static GradeParams getGradeParams(const Filter2D::ColorMatrix& matrix) noexcept;
    [[nodiscard]] static Filter2D::ColorMatrix getGlassGrade(const Glass& glass) noexcept;

    // Returns how many times a blur of the radius halves its image after the first half size, until the radius spans at most `kBlurReach` texels.
    [[nodiscard]] static std::size_t getBlurLevel(int width, int height, float radius) noexcept;

    // Returns the texels of a size of the chain that a region of the image covers, the ones it touches.
    [[nodiscard]] static std::optional<math::Rect2D> getChainRegion(const std::optional<math::Rect2D>& region, const std::vector<std::array<graphics::RenderTarget, 2>>& chain, std::size_t index) noexcept;
    void drawPostMaterial(std::size_t shadeIndex, const graphics::Texture& image, PassTarget2D pass);

    [[nodiscard]] math::Rect2D getClipScissor(const Canvas& canvas, std::uint32_t clip, const math::Rect2D& passRect) const noexcept;
    [[nodiscard]] bool showsPixels(const Canvas& canvas, std::uint32_t clip, const math::Rect2D& passRect) const noexcept;
    void applyClip(const Canvas& canvas, std::uint32_t clip, const math::Rect2D& passRect);

    // Draws the commands of a canvas into the pass, which draws into the image, or into the swapchain without one, where no glass draws.
    void drawCommands(const Canvas& canvas, std::size_t begin, std::size_t end, PassTarget2D pass, const math::Rect2D& passRect, const graphics::RenderTarget* image);
    // Returns how many records of the instance stream each instance of a command reads.
    [[nodiscard]] static std::size_t getStride(const Command& command) noexcept;
    [[nodiscard]] gpu::Device::Bindings makeBindings(const Command& command, const Shade& shade, PassTarget2D pass);
    void drawImageBlend(const Command& command, const Matrix& matrix);
    void drawBackdrop(const Canvas& canvas, const Command& command, const Matrix& matrix, const math::Rect2D& passRect);
    void drawGlass(const Canvas& canvas, const Command& command, const Matrix& matrix, const math::Rect2D& passRect);

    // Ends the pass of the destination of the glass of the first command and renders what lies behind it, and behind every later glass of the commands where nothing drawn since then reaches what it reads and whose pixels no glass before it reads, which share that end of the pass. The pass then goes on keeping what the destination holds.
    void prepareGlasses(const Canvas& canvas, std::size_t first, std::size_t end, const math::Rect2D& passRect, const graphics::RenderTarget& image);

    // Renders what lies behind a glass into its image of glass, blurred when it blurs, writing only the pixels the glass reads, and keeping the other pixels of the image when another glass of the same end of the pass already wrote them.
    void renderBehindGlass(const Canvas& canvas, const GlassDraw& draw, const math::Rect2D& passRect, const graphics::RenderTarget& image, bool keeps);

    // Returns the pixels of the destination whose colors the image behind a glass takes: the pixels it reads and the margin that its blur reaches around them.
    [[nodiscard]] static math::Rect2D getGlassSource(const math::Rect2D& read, const GlassDraw& draw, const graphics::RenderTarget& image) noexcept;

    // Returns the pixels of the pass that the draws of a command may change, or nothing when it cannot tell, such as for effects that reach past the quads of their sprites.
    [[nodiscard]] std::optional<math::Rect2D> getCommandPixels(const Canvas& canvas, const Command& command, const math::Rect2D& passRect) const;
    [[nodiscard]] std::optional<math::Rect2D> getCommandBounds(const Command& command) const;
    void drawMetaball(const Command& command, const Matrix& matrix);
    void drawDistanceField(const Command& command, const Matrix& matrix);
    void applyUniforms(const Matrix& matrix, graphics::BlendMode::Type blend, math::Vec2 viewport);
    void applyTurn();

    // Applies the fragment parameters of a draw: the edges of a fade of the frame, or of none for 0, moved with draws that the offset moves, and the form of its texture.
    // Applies the fade of a draw, taken to the coordinates of the draw through its transform, the form of its texture and its tint.
    void applyDraw(std::uint32_t fade, const math::Transform2D& transform, TextureForm form, math::Color tint = math::Color::white());
    [[nodiscard]] TextureForm getTextureForm(const graphics::TextureResource& texture) const noexcept;

    // Applies the uniforms of how a command is shaded: the lighting of lit passes, with how its blend covers the emission, the surface and the info, and the values of its material.
    void applyShade(const Shade& shade, PassTarget2D pass, Program program, graphics::BlendMode::Type blend);

    // Binds the textures of a batch program without a material, every one with the sampler of the first.
    void bindBatch(gpu::Device::Bindings& bindings, const Shade& shade, const graphics::TextureResource& texture, PassTarget2D pass);

    // Binds the textures and samplers of a material program, where slot 0 takes the texture of the draw and the slots of the textures of a batch take the others.
    void bindMaterial(gpu::Device::Bindings& bindings, const Shade& shade, const graphics::TextureResource& texture, PassTarget2D pass, Program program);

    // Returns the texture a slot of a material program takes: a texture of the material, a texture of the batch, the texture of the draw for slot 0 or white.
    [[nodiscard]] const graphics::TextureResource& getMaterialTexture(const Shade& shade, const graphics::TextureResource& texture, Program program, int slot) const;

    RendererState& state;
    graphics::FrameComposer& composer;
    bool screenGlass = false;
    std::size_t instanceCursor = 0;
    std::size_t splatBase = 0;
    std::size_t glassBase = 0;
    // The instances of the draws as the frame uploaded them, in the order of the commands.
    std::span<const GpuInstance> uploaded;
    std::size_t commandFloor = 0;
    bool identity = true;
    PassLayout2D passLayout{};

    // The pixels of the shadow atlas that the shadowed lights of the frame cast, which reach the GPU with the dynamic textures.
    std::optional<gpu::Device::ImageWrite> shadowWrite;
};

} // namespace haylen::graphics2d
