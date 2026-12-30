#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/BlurMap2D.hpp"
#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/DebugView2D.hpp"
#include "haylen/2d/graphics/DistanceField2D.hpp"
#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/2d/graphics/Filter2D.hpp"
#include "haylen/2d/graphics/Glass2D.hpp"
#include "haylen/2d/graphics/ImageBlend2D.hpp"
#include "haylen/2d/graphics/LightBuffer2D.hpp"
#include "haylen/2d/graphics/Mesh2D.hpp"
#include "haylen/2d/graphics/MeshBuffer2D.hpp"
#include "haylen/2d/graphics/MeshVertex2D.hpp"
#include "haylen/2d/graphics/NineSlice2D.hpp"
#include "haylen/2d/graphics/PartColors2D.hpp"
#include "haylen/2d/graphics/Path2D.hpp"
#include "haylen/2d/graphics/PostProcess2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/2d/graphics/Sprite2D.hpp"
#include "haylen/2d/graphics/SpriteBuffer2D.hpp"
#include "haylen/2d/graphics/SpriteData2D.hpp"
#include "haylen/2d/graphics/SpriteInstance2D.hpp"
#include "haylen/2d/graphics/SpriteLayout2D.hpp"
#include "haylen/2d/graphics/StaticSpriteBatch2D.hpp"
#include "haylen/2d/graphics/Stroke2D.hpp"
#include "haylen/2d/graphics/TextPath2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/debug/Picking.hpp"
#include "haylen/graphics/FrameSource.hpp"
#include "haylen/graphics/Gradient.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/ColorRun.hpp"
#include "haylen/text/Style.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::graphics {
class Device;
class FrameComposer;
class FrameTarget;
} // namespace haylen::graphics

namespace haylen::lighting2d {
struct Light2D;
struct Occluder2D;
} // namespace haylen::lighting2d

namespace haylen::math {
class Spline2D;
}

namespace haylen::text {
class Font;
class FontFamily;
class RichText;
struct Layout;
} // namespace haylen::text

namespace haylen::graphics2d {

class DrawList2D;
class FrameSubmitter2D;
struct CompositeLook2D;
struct GroupScope2D;
struct RendererState2D;

// Records 2D draw commands into canvases during a frame, which reach the frame as entries of the frame composer of the engine, ordered with the entries of every other renderer, and submits them to the GPU when the composer renders the frame. The built-in plugin `haylen.graphics2d` runs the renderer of an engine and provides it as the source-only service `haylen.graphics2d.Renderer2D`, which C++ code finds with `engine.getService<graphics2d::Renderer2D>()`.
class Renderer2D final : public graphics::FrameSource {
  public:
    static constexpr std::string_view kService = "haylen.graphics2d.Renderer2D";

    // The edges of the fades around a draw that the GPU takes at once, two for each of four nested areas that fade along one axis.
    static constexpr std::size_t kMaxFadeEdges = 8;

    // The kinds of canvas: a world canvas through a camera, a screen canvas in design units and a render target canvas.
    enum class CanvasKind : std::uint8_t {
        World,
        Screen,
        Target,
    };

    // Draws into a canvas that is about to close, over what it holds and in its coordinates.
    using CanvasOverlay = std::function<void(Renderer2D& renderer)>;

    // Inside each layer, draws keep their order, sort by depth, or sort by the y they stand on so lower ones draw later.
    enum class SortMode : std::uint8_t {
        Layer,
        Depth,
        Y,
    };

    // The curves that take the colors of a canvas, which knows no top, to the colors of its destination, by the names and the curves of the tone mappings of 3D: `Agx` rolls bright light off toward white and keeps the hues of dim light, `Aces` gives more contrast and warmer highlights, `Reinhard` compresses each channel so the white point reaches white, `Cineon` gives deep shadows and soft highlights, `Neutral` keeps colors up to 0.76 and compresses only what lies above, and `None` keeps the colors, which the destination clips at 1.
    enum class ToneMapping : std::uint8_t {
        None,
        Agx,
        Aces,
        Reinhard,
        Cineon,
        Neutral,
    };

    struct CanvasOptions {
        SortMode sort = SortMode::Layer;

        // Canvases reach their destination by order, lowest first, and canvases with the same order in the order they began.
        int order = 0;
        std::uint32_t visibilityMask = 0xFFFFFFFFU;
        std::optional<math::Color> ambientLight{};
        std::optional<PostProcess2D> postProcess{};
        std::optional<math::Color> clear{};

        // Keeps the scene of a lit or post-processed canvas, its emission, its groups, the images behind its glass and the images of its post-processing in half floats, so light above 1, such as the texels of a texture of high dynamic range, bright emission and the light of the light map, reaches the bloom and the post-processing with its range before the canvas reaches its destination, which keeps what it holds. It needs lighting or post-processing and a device that renders, blends and filters `Rgba16Float`, as `isHdrLighting` tells.
        bool highDynamicRange = false;

        // The last step of a lit or post-processed canvas, after its post-processing and its materials: its colors, decoded into linear light and multiplied by the exposure, go through the curve of the tone mapping, with the white point for `Reinhard`, and back into colors of the destination.
        ToneMapping toneMapping = ToneMapping::None;
        float exposure = 1.0F;
        float whitePoint = 4.0F;

        // Shows the debug drawings of `haylen.debug` over the canvas when it finishes. A canvas of an interface, such as the one the UI draws in, turns them off, since its units are not the units of the worlds and sprites they outline.
        bool debugDrawings = true;

        [[nodiscard]] bool mapsTones() const noexcept {
            return toneMapping != ToneMapping::None || exposure != 1.0F;
        }
    };

    // Whether the content of a mask draws inside its shape or outside it.
    enum class MaskMode : std::uint8_t {
        Inside,
        Outside,
    };

    // The mask of a group: the alpha of a gradient laid over the area, or of an image stretched over it, in the coordinates of the transforms pushed when the group begins, where nothing past the area covers. The group shows inside what the mask covers, or outside it.
    struct GroupMask {
        math::Rect2D area{};
        std::optional<graphics::Gradient> gradient{};
        graphics::Texture image{};
        MaskMode mode = MaskMode::Inside;
    };

    // How a group draws once it ends: the opacity of the whole image, its place among the draws of its canvas, with the blend that mixes it with what lies below, its filter and its mask. A dither above 0 shows the opacity as a pattern of cells of that size in units of the canvas that show whole or not at all, which stays put on what the canvas shows, instead of blending it.
    struct GroupOptions {
        float opacity = 1.0F;
        float dither = 0.0F;
        DrawOrder2D order{};
        Filter2D filter{};
        std::optional<GroupMask> mask{};
    };

    // How a mask draws: inside its shape or outside it, its place among the draws of its canvas, and the dither that shows its coverage as whole cells of that size in units of the canvas, such as the soft edge of a shape turned into a pattern of pixels.
    struct MaskOptions {
        MaskMode mode = MaskMode::Inside;
        float dither = 0.0F;
        DrawOrder2D order{};
    };

    // How draws fade out toward the edges of a rectangle: over the length in canvas units inward from each edge, from the strength of that edge at the edge to nothing at the length. A strength of 0 keeps the draws along its edge as they are, and 1 leaves nothing of them at the edge.
    struct Fade {
        float length = 0.0F;
        float left = 0.0F;
        float top = 0.0F;
        float right = 0.0F;
        float bottom = 0.0F;
    };

    // What a draw takes beside its place among the other draws of the canvas, one struct for each draw that takes more than its order. A sprite batch takes the part colors of each sprite, which recolor its parts through the part mask of the order.
    struct BatchDraw {
        DrawOrder2D order{};
        std::span<const PartColors2D> partColors{};
    };

    struct StaticDraw {
        DrawOrder2D order{};
        math::Vec2 offset{};
    };

    struct NineSliceDraw {
        DrawOrder2D order{};
        float borderScale = 1.0F;
    };

    struct RichTextDraw {
        DrawOrder2D order{};
        math::Vec2 scale{1.0F, 1.0F};
        math::Color tint = math::Color::white();
    };

    struct TrianglesDraw {
        DrawOrder2D order{};
        bool fadeEdges = true;
    };

    struct MeshDraw {
        DrawOrder2D order{};
        math::Transform2D transform{};
        bool fadeEdges = true;
    };

    struct PathDraw {
        DrawOrder2D order{};
        math::Transform2D transform{};
    };

    // How `drawMetaballs` shows the surface where its soft circles meet: the fill color, and an outline in the band of the field just above the threshold. The field adds up to 1 at the center of a lone circle, whose surface reaches the radius at the default threshold.
    struct MetaballStyle {
        math::Color color = math::Color::white();
        math::Color outlineColor = math::Color::transparent();
        float outlineWidth = 0.0F;
        float threshold = 0.5F;
    };

    // How `drawDistanceField` shows a field over its area, each part over the one before: the shadows that the shapes cast from the light, whose edges the softness widens by that share of the distance from the shape to the point it shades, so a larger softness gives softer shadows, the glow that fades out over its radius around the shapes, the outline of its width along their edges and the fill inside them. The light and the sizes take the units of the field.
    struct DistanceFieldStyle {
        math::Color fill = math::Color::transparent();
        math::Color outlineColor = math::Color::white();
        float outlineWidth = 1.0F;
        math::Color glowColor = math::Color::transparent();
        float glowRadius = 0.0F;
        std::optional<math::Vec2> light{};
        math::Color shadowColor{0.0F, 0.0F, 0.0F, 0.6F};
        float softness = 0.125F;
    };

    // A textured draw that a canvas holds: the corners of a sprite, of a piece of a nine-slice or of a baked batch, or the bounds of a block of text, with the label of the texture of the first quad of a draw.
    struct Drawn {
        std::array<math::Vec2, 4> corners{};
        bool text = false;
        std::string_view label{};
    };

    using DrawnVisitor = std::function<void(const Drawn& drawn)>;

    struct Stats {
        std::size_t canvases = 0;
        std::size_t passes = 0;
        std::size_t drawCalls = 0;
        std::size_t sprites = 0;
        std::size_t instances = 0;
        std::size_t vertices = 0;
        std::size_t indices = 0;
        std::size_t pathBuilds = 0;
        std::size_t lights = 0;
        std::size_t occluders = 0;
        std::size_t shadows = 0;
        std::size_t textureSwitches = 0;
        std::size_t uploadedBytes = 0;
    };

    Renderer2D();
    ~Renderer2D() override;

    Renderer2D(const Renderer2D&) = delete;
    Renderer2D& operator=(const Renderer2D&) = delete;

    // Makes the GPU objects of the renderer on the device, and drops them again, which its plugin does as it starts and stops. A renderer draws only while it runs, so `beginWorld`, `beginScreen`, `beginTarget` and `createStaticBatch` throw `std::logic_error` before it starts and after it stops. Throws `std::logic_error` when the renderer already runs.
    void start(graphics::Device& device, core::JobSystem& jobs, graphics::FrameComposer& composer);
    void stop() noexcept;
    [[nodiscard]] bool isRunning() const noexcept;

    // Lets go of the rasters of vector images that the last frames did not draw, as a low memory warning of the system asks. A later draw makes them again.
    void releaseUnshown();

    // World canvases draw through the camera into its viewport, or across the visible area when it has none. Screen canvases use design coordinates of the visible area. Render target canvases draw through the camera into the target, where a camera viewport is in target pixels. World and render target canvases take lighting and post-processing. A camera whose position, offset, shake or rotation is not finite, or whose viewport or zoom shows no area, throws `std::invalid_argument`.
    void beginWorld(const Camera2D& camera, const CanvasOptions& options = kDefaultCanvas);
    void beginScreen(const CanvasOptions& options = kDefaultCanvas);
    void beginTarget(const graphics::RenderTarget& target, const Camera2D& camera, const CanvasOptions& options = kDefaultCanvas);

    // Replays the commands of a draw list into the open canvas in one call, inside the transforms, tints and clips the canvas has open, in the default draw order, the whole list or the commands from the first to the one before the end, skipping its marks. A list replayed in parts may push a clip, a fade or a filter in one part and pop it in a later one. Throws `std::out_of_range` for a range past the end of the list.
    void drawList(const DrawList2D& list);
    void drawList(const DrawList2D& list, std::size_t first, std::size_t end);

    // Replays a whole list as one thing among the draws of a canvas that sorts, such as a character made of many images. Every draw of the list takes the layer, the depth, the visibility and the light of the order and keeps its own blend, material and normal map, and the draws of one list draw in the order it recorded them. A canvas that sorts by y sorts the list by the origin of the transforms that are open, moved by the sort offset. A list that the visibility mask of the canvas leaves out draws nothing.
    void drawList(const DrawList2D& list, const DrawOrder2D& order);

    // A sprite or a batch whose order has a part mask recolors its parts with the part colors of each sprite, where a batch gives white to the sprites past the end of its part colors.
    void draw(const Sprite2D& sprite);
    void drawBatch(const graphics::Texture& texture, std::span<const SpriteInstance2D> sprites, const BatchDraw& draw = kDefaultBatch);

    // Draws the sprites a buffer of floats holds, each one the template of the layout with the fields the values give it, without a sprite list in between.
    void drawBatch(const graphics::Texture& texture, std::span<const float> values, const SpriteLayout2D& layout, const DrawOrder2D& order = {});

    // Draws sprites that pick their texture by their data among up to `SpriteData2D::kMaxTextures` textures with the same filter, wrap and mipmaps, in one draw call, and hand the material of the order the numbers of their data, where sprites past the end of the data take the first texture and zeros. A batch with several textures draws without a part mask, a normal map or a distortion.
    void drawBatch(std::span<const graphics::Texture> textures, std::span<const SpriteInstance2D> sprites, std::span<const SpriteData2D> data, const BatchDraw& draw = kDefaultBatch);
    void drawBatch(std::span<const graphics::Texture> textures, std::span<const float> values, const SpriteLayout2D& layout, const DrawOrder2D& order = {});

    // Draws a baked batch shifted by an offset in world units, which lets parallax layers reuse one batch. A baked batch takes no part mask.
    void drawStatic(const StaticSpriteBatch2D& batch, const StaticDraw& draw = kDefaultStatic);

    // Draws the sprites that the GPU wrote into the buffers on the texture in one draw call, whose count the draw record of the buffers holds. A buffer draw takes no part mask and no distortion, and covers the whole canvas for what reads behind it, such as glass. Throws `std::invalid_argument` for buffers of the wrong usage or a record past the end of the arguments.
    void drawSpriteBuffer(const graphics::Texture& texture, const SpriteBuffer2D& sprites, const DrawOrder2D& order = {});

    // Draws the mesh that the GPU wrote into the buffers on the texture, or in plain colors without one, in one draw call, as `drawSpriteBuffer` draws sprites.
    void drawMeshBuffer(const graphics::Texture& texture, const MeshBuffer2D& mesh, const DrawOrder2D& order = {});
    void drawNineSlice(const NineSlice2D& slice, const math::Rect2D& area, math::Color color = math::Color::white(), const NineSliceDraw& draw = kDefaultNineSlice);

    // Draws a vector image in the place, size and look of the sprite, whose texture and source come from the raster of the image at the scale it covers on the screen, made on the task pool and kept in the vector atlas of the renderer. A sprite without a size takes the size of the image. A vector image draws without a part mask.
    void drawVector(const graphics::VectorImage& image, const Sprite2D& sprite);

    // Draws plain text with a font alone or with a family and its fallbacks, turned and stretched by the style around the position, where its anchor lands.
    void drawText(text::Font& font, std::string_view content, math::Vec2 position, const text::Style& style = {}, const DrawOrder2D& order = {});
    void drawText(text::FontFamily& family, std::string_view content, math::Vec2 position, const text::Style& style = {}, const DrawOrder2D& order = {});

    // Draws text that a font or a family laid out with the style, turned and stretched by the style around the position, where its anchor lands, so text laid out once draws every frame without shaping it again. The runs of colors, in the order of the text and apart from each other, fill the characters they cover in their colors instead of the color of the style, as the syntax colors of code do. The fonts of the layout must live through the call. Throws `std::invalid_argument` for runs that end before they begin, overlap or go out of order.
    void drawText(const text::Layout& layout, math::Vec2 position, const text::Style& style = {}, std::span<const text::ColorRun> colors = {}, const DrawOrder2D& order = {});

    // Draws rich text with the top-left of its block at the position, scaled from that corner and with its colors multiplied by the tint. A y-sorted canvas sorts it by the bottom of the block.
    void drawRichText(text::RichText& richText, math::Vec2 position, const RichTextDraw& draw = kDefaultRichText);

    // Draw text along a path, whose alignment, offset and distance place it, with the baseline of its first line on the path and every glyph turned by the direction of the path at its middle, so no glyph bends. The scale of the style stretches the text along the path and away from it, and its anchor and rotation must stay at their defaults, since the path places and turns the text. A y-sorted canvas sorts the text by the point of the path at its middle. Throw `std::invalid_argument` for a style with an anchor or a rotation, and for runs of colors as `drawText` does.
    void drawTextOnPath(text::Font& font, std::string_view content, const TextPath2D& path, const text::Style& style = {}, const DrawOrder2D& order = {});
    void drawTextOnPath(text::FontFamily& family, std::string_view content, const TextPath2D& path, const text::Style& style = {}, const DrawOrder2D& order = {});
    void drawTextOnPath(const text::Layout& layout, const TextPath2D& path, const text::Style& style = {}, std::span<const text::ColorRun> colors = {}, const DrawOrder2D& order = {});

    // Draws rich text along a path as `drawTextOnPath` draws plain text, scaled along the path and away from it and with its colors multiplied by the tint.
    void drawRichTextOnPath(text::RichText& richText, const TextPath2D& path, const RichTextDraw& draw = kDefaultRichText);

    // Draws triangles of a texture, or of white without one, whose outline, the edges that only one triangle holds, fades over one pixel of the destination like the edges of every other shape, unless `fadeEdges` is off, which suits triangles that already fade their own edges or that meet other meshes edge to edge. Throws `std::invalid_argument` for a count of indices that is not a multiple of three or an index past the last vertex.
    void drawMesh(const graphics::Texture& texture, std::span<const MeshVertex2D> vertices, std::span<const std::uint32_t> indices, const TrianglesDraw& draw = kDefaultTriangles);

    // Draws a kept mesh with its vertices placed by the transform.
    void drawMesh(const Mesh2D& mesh, const MeshDraw& draw = kDefaultMesh);

    // Draws a line through the points with the joins, caps, widths, colors, texture and dashes of the stroke, whose edges fade over one pixel of the destination. Throws `std::invalid_argument` for a stroke whose values cannot draw.
    void drawStroke(std::span<const math::Vec2> points, const Stroke2D& stroke, const DrawOrder2D& order = {});

    // Draws a stroke along the spline, flattened so the straight lines between its points stay within a quarter pixel of the curve, closed when the spline is. Throws `std::invalid_argument` for a stroke with widths or colors for each point, which a curve does not have.
    void drawStroke(const math::Spline2D& spline, const Stroke2D& stroke, const DrawOrder2D& order = {});
    void drawImageBlend(const ImageBlend2D& blend, const DrawOrder2D& order = {});

    // Lights and occluders belong to lit canvases, and a light draws in the order it was drawn over the lights before it. A light that is not visible draws nothing. Both take the coordinates of the canvas, so they throw `std::logic_error` while a transform is pushed.
    void drawLight(const lighting2d::Light2D& light);
    void drawOccluder(const lighting2d::Occluder2D& occluder);

    // Draws the lights that the GPU wrote into the buffers in one draw call, in the order of the lights drawn before and after it. Throws what `drawLight` throws, and `std::invalid_argument` for buffers of the wrong usage, a record past the end of the arguments, or a shared light that is directional or casts shadows.
    void drawLightBuffer(const LightBuffer2D& lights);

    // Adds up a soft circle of the radius around every point into a field and draws the surface where the field reaches the threshold, which merges nearby circles into one smooth shape, such as a liquid made of particles.
    void drawMetaballs(std::span<const math::Vec2> points, float radius, const MetaballStyle& style = kDefaultMetaballs, const DrawOrder2D& order = {});

    // Draws the shadows, glow, outline and fill of the shapes that a distance field measured, over the area of the field. Throws `std::invalid_argument` for a negative width or radius and a softness that is not positive, and `std::logic_error` for a field that `DistanceField2D::upload` has not put on the device yet.
    void drawDistanceField(const DistanceField2D& field, const DistanceFieldStyle& style = kDefaultDistanceField, const DrawOrder2D& order = {});

    void drawRect(const math::Rect2D& rect, math::Color color, const DrawOrder2D& order = {});

    // Lines, polylines and the outlines of rectangles draw as strokes with butt ends and miter joins, so their edges fade over one pixel of the destination, a line thinner than a pixel fades by the share of the pixels it covers and a translucent line covers every pixel once. The outline of a rectangle runs inside it, and a thickness of 0 or less draws nothing.
    void drawRectOutline(const math::Rect2D& rect, float thickness, math::Color color, const DrawOrder2D& order = {});
    void drawLine(math::Vec2 from, math::Vec2 to, float thickness, math::Color color, const DrawOrder2D& order = {});
    void drawPolyline(std::span<const math::Vec2> points, float thickness, math::Color color, bool closed = false, const DrawOrder2D& order = {});

    // Circles, ellipses, rings, arcs and shapes draw as one quad each, whose edges the shader covers, so they fade over one pixel of the destination at any size.
    void drawCircle(math::Vec2 center, float radius, math::Color color, const DrawOrder2D& order = {});
    void drawEllipse(math::Vec2 center, math::Vec2 radii, math::Color color, const DrawOrder2D& order = {});
    void drawRing(math::Vec2 center, float radius, float thickness, math::Color color, const DrawOrder2D& order = {});
    void drawArc(math::Vec2 center, float radius, float thickness, float startAngle, float endAngle, math::Color color, const DrawOrder2D& order = {});

    // Draws the shape as one quad whose edges the shader covers, or, with a polygon, as the triangles that the polygon keeps between draws, whose edges fade over the same pixel of the destination. Throws `std::invalid_argument` for negative radii, a negative border width or softness, and a polygon with a sweep below a full turn.
    void drawShape(const Shape2D& shape, const DrawOrder2D& order = {});

    // Draws a box over the rectangle with its background, border, corners, shadows and outline, each as one quad whose edges the shader covers, so they fade over one pixel of the destination at any size. A box that only rounds its corners alike and has one solid border draws as a shape with the shape program, and any other box draws with the variant of the box program that its features need, so it pays only for what it shows. A box with a polygon draws the triangles of its polygon instead, its fill and border as one mesh and each shadow through a blurred image. Throws `std::invalid_argument` for negative radii, widths, dashes, gaps or blurs, an exponent of a superellipse corner outside `Box2D::kMinExponent` to `Box2D::kMaxExponent`, values that are not finite, a material or a distortion.
    void drawBox(const math::Rect2D& rect, const Box2D& box, const DrawOrder2D& order = {});

    // Draws glass in the shape over what the canvas and the canvases before it in its destination drew behind it this frame, which a glass inside a group reads from the image of the group alone. The color of the shape multiplies the glass, its border draws over it and its texture stays empty, since the glass shows the image behind it. A material shades the glass with its shape program, which reads the image behind with `haylen_backdrop`. Each glass ends the pass of its destination, blurs what it reads in smaller images and goes on in a new pass, and a screen whose canvases hold glass draws into an image of its own that reaches the swapchain at the end of the frame. Throws `std::invalid_argument` for a shape with a texture, values the shape cannot draw, a negative blur, saturation, brightness, rim width or refraction, a map of the blur that cannot draw, a rim outside 0 to 1, a polygon with a material or a sweep below a full turn, or a canvas with ambient light.
    void drawGlass(const Shape2D& shape, const Glass2D& glass, const DrawOrder2D& order = {});

    // Fills a circle of the radius at every point, all of the one color of `colors` or each of its own, as one quad each of the shape program, which merge into one draw call. Throws `std::invalid_argument` for colors of another count.
    void drawPoints(std::span<const math::Vec2> points, float radius, std::span<const math::Color> colors, const DrawOrder2D& order = {});

    // A polygon fills the triangles of its outline and fades its edge out over one pixel of the destination.
    void drawPolygon(std::span<const math::Vec2> points, math::Color color, const DrawOrder2D& order = {});

    // Fills a shape of outlines by the nonzero rule, so an outline wound opposite to the outline around it cuts a hole, and fades only its outer outline and its holes, so outlines that share edges, such as the convex pieces of a shape or the chunks of a terrain, join without a seam.
    void drawPolygon(std::span<const std::vector<math::Vec2>> shape, math::Color color, const DrawOrder2D& order = {});

    // Fills the same shape given as the points of its outlines one after another and the number of points of each, which a shape that lives in flat storage draws without a copy. Throws `std::invalid_argument` when the counts do not add up to the points.
    void drawPolygon(std::span<const math::Vec2> points, std::span<const std::uint32_t> counts, math::Color color, const DrawOrder2D& order = {});

    // Fills a path by its rule and strokes its outlines, each closed where the path closes it, with the points of the path placed by the transform, which also scales the width of the stroke. The curves stay within a quarter pixel of the destination and the edges fade over one pixel at any scale, and a path that draws again unchanged at the same scale reuses its triangles. A stroke throws `std::invalid_argument` for widths or colors for each point, which a path does not have, or for values that cannot draw.
    void fillPath(const Path2D& path, const Path2D::Fill& fill = {}, const PathDraw& draw = kDefaultPath);
    void strokePath(const Path2D& path, const Stroke2D& stroke, const PathDraw& draw = kDefaultPath);

    // Outlines every textured quad and text block the open canvas holds so far, in the color, and names each sprite after the path of its texture with the family, at a size in units of the destination: sprites, batches, nine-slice pieces, baked batches and glyphs drawn together.
    void drawBounds(text::FontFamily& family, math::Color color, float labelSize);

    // Calls the visitor with every textured quad and text block the open canvas holds so far, in canvas coordinates, the way `drawBounds` outlines them. The visitor may draw, and what it draws is not visited.
    void visitDrawn(const DrawnVisitor& visitor) const;

    // Hands the draws that can be picked to the picking of the debug tools, or to none with null. The picking must outlive the renderer or be removed first.
    void setPicking(debug::Picking* value) noexcept;

    // Whether the draws that can be picked offer themselves now, which they do only while the picking looks for a hit or follows a selection.
    [[nodiscard]] bool isPicking() const noexcept {
        return picking != nullptr && picking->isActive();
    }

    // Whether the picking looks for its hit in this frame, so a drawer records what its tags name.
    [[nodiscard]] bool isPickSearching() const noexcept {
        return picking != nullptr && picking->isSearching();
    }

    // Where the draws of the open canvas reach the screen, by the transforms and the clip that are pushed now, so what draws can later tell what lies under a point.
    struct ScreenPlacement {
        // From the coordinates of the canvas and from those of the next draw to the design units of the screen, and the pixels of the framebuffer in a unit of the next draw.
        math::Transform2D canvas{};
        math::Transform2D draws{};
        float pixelsPerUnit = 1.0F;

        // The area of the screen that the canvas covers, in design units, and the clip in the coordinates of the canvas, or none.
        math::Rect2D area{};
        std::optional<math::Rect2D> clip{};

        // The order of the canvas among those of the frame, its place among them, how it sorts its draws and the layers that it adds to them.
        int order = 0;
        std::size_t index = 0;
        SortMode sort = SortMode::Layer;
        int layerOffset = 0;

        // Whether a draw shows at the point in design units.
        [[nodiscard]] bool covers(math::Vec2 point) const;
    };

    // Returns where the next draw reaches the screen, or nothing in a canvas that draws into a render target or a capture and under a transform that shows nothing. A draw inside a group takes the place of the canvas around the group. It needs an active canvas.
    [[nodiscard]] std::optional<ScreenPlacement> getScreenPlacement() const;

    // Offers a thing that the open canvas draws to the picking, with its placement in the coordinates of the pushed transforms: the transform from the space of its position to the canvas and its corners in the canvas. Only world and screen canvases that reach the screen take part, and a draw inside a group takes the place of the canvas around the group. It needs an active canvas.
    void offerPick(const debug::Picking::Tag& tag, const debug::Picking::Placement& placement, int layer);

    // Runs an overlay in every canvas just before it closes, with the clips and layer offsets of the canvas cleared, such as the debug drawings of the engine. Overlays never run while an overlay draws, and an overlay leaves once its connection or its owner ends.
    core::Connection addCanvasOverlay(CanvasOverlay overlay, core::Lifetime owner = {});

    // Returns the kind of the open canvas. It needs an active canvas.
    [[nodiscard]] CanvasKind getCanvasKind() const;

    // Returns the options the open canvas began with. It needs an active canvas.
    [[nodiscard]] const CanvasOptions& getCanvasOptions() const;

    // Names the canvas kinds `world`, `screen` and `target`.
    [[nodiscard]] static std::string_view canvasKindName(CanvasKind value) noexcept;

    // Restricts the following draws of the open canvas to a rectangle in the coordinates of the pushed transforms until popped, inside the clips around it. A rectangle that the transforms keep upright clips by the scissor of the GPU. A rectangle with rounded corners, or one that the transforms turn or skew, clips through a mask of its shape, whose edge fades over one pixel of the destination, so what it holds draws as one image with the default draw order, as a mask draws. Throws `std::invalid_argument` for a negative radius, and `popClip` throws `std::logic_error` while a group or mask that began inside the clip is open.
    void pushClip(const math::Rect2D& rect, float radius = 0.0F);
    void popClip();

    // Places the following draws of the open canvas through the transform, after the transforms pushed before it, until popped: sprites, batches, nine-slices, text, meshes, strokes, shapes, polygons, paths, glass, image blends and metaballs, whose edges still fade over one pixel of the destination wherever the transform puts them. The clips and fades pushed while it is open take its coordinates too. A canvas starts without transforms and tints, and the groups and masks inside it keep them.
    void pushTransform(const math::Transform2D& transform);
    void popTransform();

    // Multiplies the color and the alpha of the following draws of the open canvas by the tint, after the tints pushed before it, until popped. Lights keep their own colors.
    void pushTint(math::Color tint);
    void popTint();

    // Draws what follows until `endGroup` into an image of the open canvas, which then draws as one with the opacity, the dither and the draw order of the options, so overlapping parts fade together. A group sorts its draws among themselves like a canvas of its own and composites with the blend of its order, unlit and without post-processing of its own, a blend that mixes with what lies below reads a copy of what its canvas drew before it, and a canvas that ends closes the groups and masks it has open. The colors of its filter grade the image as it composites, at no cost beyond the group, its blur and its drop shadow blur the image through images of half its size and smaller over the pixels its draws cover, so their cost follows that area and not the radius, and its mask cuts what it drew before its filter, so a drop shadow falls under the masked image. Throws `std::invalid_argument` for an opacity outside 0 to 1, a negative dither, a map of the blur of its filter that cannot draw, or a mask with neither a gradient nor an image or with both.
    void beginGroup(const GroupOptions& options);
    void endGroup();

    // Records what follows until `endMaskShape` as the shape of a mask, drawn with anything, and draws what follows from there until `popMask` only inside the shape or outside it, through the coverage of the shape, soft edges included, as one image with the draw order of the options. Masks and groups nest. Throws `std::invalid_argument` for a negative dither.
    void pushMask(const MaskOptions& options);
    void endMaskShape();
    void popMask();

    // The groups and masks that the open canvas has open, and the end of those past the first `count` of them, as a canvas that ends closes them all, for code that lets go of what a call that failed left open.
    [[nodiscard]] std::size_t getOpenGroupCount() const noexcept;
    void closeGroups(std::size_t count);

    // Fades the alpha of the following draws of the current canvas out toward the edges of a rectangle in canvas coordinates until popped, so what lies below them shows through. A fade does not clip, and draws past an edge that fades fade further, down to nothing. Nested fades multiply, and a draw takes the edges of the fades around it whose fade reaches into its clip, at most `kMaxFadeEdges`, past which it throws `std::length_error`. Throws `std::invalid_argument` for a negative length or a strength outside 0 to 1.
    void pushFade(const math::Rect2D& rect, const Fade& fade);
    void popFade();

    // Adds the offset to the layer of the following draws of the current canvas until popped. Nested offsets add up.
    void pushLayerOffset(int offset);
    void popLayerOffset();

    [[nodiscard]] StaticSpriteBatch2D createStaticBatch(const graphics::Texture& texture, std::span<const SpriteInstance2D> sprites);
    [[nodiscard]] const graphics::Texture& getLightTexture() const noexcept;

    // Tells whether light maps store light in floating point, where the GPU device can render, blend and filter it, so lights brighter than 1 brighten the scene beyond its unlit colors. Otherwise light saturates at 1.
    [[nodiscard]] bool isHdrLighting() const noexcept;
    [[nodiscard]] const Stats& getStats() const noexcept;

    // What the world and screen canvases show in place of their picture, from the next frame until another call changes it. A frame of the view `Overdraw` starts white, and every draw darkens each pixel that it covers by one step, from yellow through red to black, whatever its texture, its blend mode or its material, and the draws of a group count like the ones around it. It leaves out the lights, the post-processing and the blurs, which are passes over the whole screen, and what the app draws into a render target keeps its picture.
    void setDebugView(DebugView2D value) noexcept;
    [[nodiscard]] DebugView2D getDebugView() const noexcept;
    [[nodiscard]] math::Rect2D getCanvasBounds() const noexcept;

    // Returns the area that the next draw may show, in the coordinates of that draw: what the canvas shows inside the open clip, seen through the transforms pushed on the canvas. A draw outside it shows nothing, so tile layers, maps, node trees and parallax layers leave out what lies outside. It is empty without an open canvas and under a transform that shows nothing.
    [[nodiscard]] math::Rect2D getDrawBounds() const noexcept;

    // Returns the length in canvas coordinates of one unit of the destination, a design unit on the screen or a pixel of a render target, so outlines keep their thickness at any zoom. It needs an active canvas.
    [[nodiscard]] float getCanvasUnitSize() const;

    // Returns the length in the coordinates of the next draw of one pixel of the destination, through the transforms pushed on the canvas, so the edges that a buffer draw fades by hand stay one pixel wide. It needs an active canvas.
    [[nodiscard]] float getPixelSize() const;

    // Tells whether the open canvas is lit, the only kind of canvas that takes lights. It needs an active canvas.
    [[nodiscard]] bool isCanvasLit() const;

    // The steps of the frame that the composer runs. A world or screen canvas is an entry that reaches the screen or a capture of the composer, and a render target canvas is one that renders into its target alone.
    void beginFrame(graphics::FrameComposer& composer) override;
    void closeEntry() override;
    void prepare(graphics::FrameComposer& composer) override;
    void upload(graphics::FrameComposer& composer) override;
    [[nodiscard]] bool readsScreen() const override;
    void addOffscreenPasses(graphics::FrameComposer& composer, std::size_t entry) override;
    void addCompositePasses(graphics::FrameComposer& composer, std::size_t entry, graphics::FrameTarget& target) override;
    void endFrame() noexcept override;
    void reportStats(debug::Counters& counters) const override;

  private:
    // The renderer of maps shares its work of a frame among the draws of its layers.
    friend class TileMapRenderer2D;

    // The number of the frame that the renderer records, which grows with every frame.
    [[nodiscard]] std::uint64_t getFrame() const noexcept;

    static const CanvasOptions kDefaultCanvas;
    static const BatchDraw kDefaultBatch;
    static const StaticDraw kDefaultStatic;
    static const NineSliceDraw kDefaultNineSlice;
    static const RichTextDraw kDefaultRichText;
    static const TrianglesDraw kDefaultTriangles;
    static const MeshDraw kDefaultMesh;
    static const PathDraw kDefaultPath;
    static const MetaballStyle kDefaultMetaballs;
    static const DistanceFieldStyle kDefaultDistanceField;

    // A soft circle whose kernel spans this many radii reaches the threshold of 0.5 at its radius, since `(1 - d^2)^2` is 0.5 at `d = sqrt(1 - sqrt(0.5))`.
    static constexpr float kMetaballReach = 1.8477591F;

    void requireRunning() const;
    // Throws `std::invalid_argument` for a map of a progressive blur that cannot draw.
    static void checkBlurMap(const BlurMap2D& map);
    static void validatePostProcess(const CanvasOptions& options);
    void validateRange(const CanvasOptions& options) const;

    // Throws `std::invalid_argument` for a camera whose view of the screen has no area that a canvas can show.
    static void checkCamera(const Camera2D& camera, const math::Rect2D& screen);
    void requireBlendedColor(const graphics::RenderTarget& target) const;
    static void requirePathStyle(const text::Style& style);
    [[nodiscard]] static math::Vec2 getPathMiddle(const text::Layout& layout, const TextPath2D& path, math::Vec2 scale) noexcept;

    [[nodiscard]] static std::vector<std::uint8_t> radialFalloff(int size);
    [[nodiscard]] static std::vector<std::uint8_t> metaballKernel(int size);
    [[nodiscard]] static float lowestPoint(std::span<const math::Vec2> points) noexcept;

    // Returns how much the transform stretches lengths along the axis it stretches the least.
    [[nodiscard]] static float getLeastScale(const math::Transform2D& transform) noexcept;

    // Replays the commands of a list from the first to the one before the end, each in the order with its own blend, material and normal map.
    void replay(const DrawList2D& list, std::size_t first, std::size_t end, const DrawOrder2D& order);

    // Opens a clip whose mask, when it needs one, draws in the order.
    void openClip(const math::Rect2D& rect, float radius, const DrawOrder2D& order);

    // Adds a clip of the scissor of the GPU, a rectangle in canvas coordinates inside the clips around it.
    void openScissor(const math::Rect2D& rect);
    void addMesh(const graphics::Texture& texture, std::span<const MeshVertex2D> vertices, std::span<const std::uint32_t> indices, const DrawOrder2D& order, const math::Transform2D* transform, bool fadeEdges);

    // Checks a buffer of a buffer draw, which serves the role with the usage, and the draw record of its arguments, then keeps the buffers for the frame and returns their place in it.
    static void requireUsage(const graphics::Buffer& buffer, bool graphics::Buffer::Usage::* usage, std::string_view role, std::string_view name);
    static void requireRecord(const graphics::Buffer& arguments, std::size_t offset, std::size_t size);
    [[nodiscard]] std::int32_t addBufferDraw(graphics::Buffer vertices, graphics::Buffer indices, graphics::Buffer arguments, std::size_t offset);

    // Opens the canvas of a group over the open canvas, and closes it again, moving its draws ahead of those of the canvas it drew over, which then opens again.
    void openGroup(GroupScope2D scope);
    void closeGroup();

    // Draws the image of a group that ended into the canvas it drew over, under its drop shadow when its filter has one, and draws the mask of a group as the shape of its mask.
    void composite(const GroupScope2D& scope);
    void addComposite(const GroupScope2D& scope, const DrawOrder2D& order, bool backdrop, const CompositeLook2D& look);
    void drawGroupMask(const GroupMask& mask);
    [[nodiscard]] static Filter2D::ColorMatrix getShadowMatrix(math::Color color) noexcept;

    // Runs the overlays in the open canvas and closes it.
    void finishCanvas();
    void drawFlash();
    void runOverlays();

    // Adds `count` sprites of the textures, where `spriteAt` returns the sprite at an index from any worker thread, `partsAt` its part colors when the order recolors them, and `dataAt` its data when the sprites have any.
    template <typename SpriteAt, typename PartsAt, typename DataAt> void addBatch(std::span<const graphics::Texture> textures, std::size_t count, const DrawOrder2D& order, const SpriteAt& spriteAt, const PartsAt& partsAt, const DataAt& dataAt, bool hasData);

    // Throws when the textures cannot share one draw call, or when a sprite names a texture the batch lacks.
    template <typename DataAt> static void checkBatch(std::span<const graphics::Texture> textures, std::size_t count, const DataAt& dataAt, bool hasData);

    std::unique_ptr<RendererState2D> state;
    std::unique_ptr<FrameSubmitter2D> submitter;
    debug::Picking* picking = nullptr;
};

} // namespace haylen::graphics2d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::Renderer2D::MaskMode> : EnumTable<haylen::graphics2d::Renderer2D::MaskMode> {
    static constexpr std::array<Entry, 2> kNames{{{"inside", Value::Inside}, {"outside", Value::Outside}}};
};

template <> struct EnumNames<haylen::graphics2d::Renderer2D::CanvasKind> : EnumTable<haylen::graphics2d::Renderer2D::CanvasKind> {
    static constexpr std::array<Entry, 3> kNames{{{"world", Value::World}, {"screen", Value::Screen}, {"target", Value::Target}}};
};

template <> struct EnumNames<graphics2d::Renderer2D::ToneMapping> : EnumTable<graphics2d::Renderer2D::ToneMapping> {
    static constexpr std::array<Entry, 6> kNames{{{"none", Value::None}, {"agx", Value::Agx}, {"aces", Value::Aces}, {"reinhard", Value::Reinhard}, {"cineon", Value::Cineon}, {"neutral", Value::Neutral}}};
};

template <> struct EnumNames<graphics2d::Renderer2D::SortMode> : EnumTable<graphics2d::Renderer2D::SortMode> {
    static constexpr std::array<Entry, 3> kNames{{{"layer", Value::Layer}, {"depth", Value::Depth}, {"y", Value::Y}}};
};

} // namespace haylen::core
