#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/TextPath3D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/text/ColorRun.hpp"
#include "haylen/text/Gradient.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/Style.hpp"

namespace haylen::graphics3d {

// Turns laid out text into the vertices of one mesh on the plane of `x` and `y`, or along a path, with a batch of triangles for each page and look of its glyphs, which the shader `text3d` draws. The batches lie on each other in their order: for plain text the shadow, the outline, the fill and the lines, and for rich text the backgrounds, the glows, the shadows, the images, the outlines, the glyphs and the lines. It keeps its storage between texts.
class TextMesher3D final {
  public:
    // What the material of a batch draws by: its page or image, or no texture for a plain box, whether it holds colors rather than a distance field, whether only its alpha shows, in the color of the vertices, and how the edge of its glyphs lies, as `text3d.glsl` reads it.
    struct Look {
        graphics::Texture texture{};
        bool image = false;
        bool silhouette = false;
        float outline = 0.0F;
        float softness = 0.0F;
        float weight = 0.0F;
        float step = 0.0F;

        friend bool operator==(const Look&, const Look&) = default;
    };

    struct Batch {
        Look look{};
        std::uint32_t firstIndex = 0;
        std::uint32_t indexCount = 0;

        friend bool operator==(const Batch&, const Batch&) = default;
    };

    // The units of the mesh in a pixel of the text, the point of the block that lies on the origin as a share of its size, the path that its first line follows, or null, and the least width of the outline of every letter as a share of its size, black or white against its color, which a person who asked for more contrast reads by, or 0, and the color that multiplies every color of the text besides those outlines, which keep their own.
    struct Placement {
        float pixelSize = 1.0F;
        math::Vec2 anchor{0.5F, 0.5F};
        const TextPath3D* path = nullptr;
        float contrastOutline = 0.0F;
        math::Color tint = math::Color::white();
    };

    // Gives the texture that shows the whole vector image of a color glyph.
    using ImageSource = std::function<graphics::Texture(const graphics::VectorImage&)>;

    explicit TextMesher3D(ImageSource glyphImages);

    void buildText(const text::Layout& layout, const text::Style& style, std::span<const text::ColorRun> colors, const Placement& placement);
    void buildRichText(const text::Layout& layout, const Placement& placement);

    // The vertices and indices of the last text, whose submeshes take one material for each batch.
    [[nodiscard]] const MeshData3D& getData() const noexcept {
        return data;
    }
    [[nodiscard]] std::span<const Batch> getBatches() const noexcept {
        return batches;
    }

    // The box around the vertices, empty at the origin without any.
    [[nodiscard]] math::Box3D getBox() const;

  private:
    // The layers plain text draws, from the bottom up.
    enum class Layer : std::uint8_t {
        Shadow,
        Outline,
        Fill,
    };

    // Where a point of the layout lands and the directions of its lines and of the tops of its glyphs there.
    struct Frame {
        math::Vec2 local{};
        math::Vec3 position{};
        math::Vec3 right{1.0F, 0.0F, 0.0F};
        math::Vec3 up{0.0F, 1.0F, 0.0F};
    };

    // A corner of a piece of the text: its place in the layout, its texture coordinates and its color in linear light.
    struct Corner {
        math::Vec2 point{};
        math::Vec2 uv{};
        math::Color color{};
    };

    // A glyph as its pieces land: the frame and the region of its page they share, and how the glyph leans around its baseline and moves once a gradient cut it.
    struct GlyphPlace {
        Frame frame{};
        math::Vec2 region{};
        float skew = 0.0F;
        float baseline = 0.0F;
        math::Vec2 offset{};
    };

    // The width in pixels and the color of the outline of a letter, and whether the contrast that the text asks for picked that color, which no tint changes.
    struct Edge {
        float width = 0.0F;
        math::Color color{};
        bool picked = false;
    };

    // A gradient with its run over the line of a glyph.
    struct Ramp {
        const text::Gradient* gradient = nullptr;
        text::Gradient::Line line{};

        [[nodiscard]] float getPosition(math::Vec2 point) const noexcept {
            return line.base + math::Vec2::dot(point, line.slope);
        }
    };

    // The least contrast of an outline with the letter inside it, as the contrast rules of accessibility ask of small text.
    static constexpr float kLeastContrast = 4.5F;

    // The pieces that a gradient splits into besides its stops, since the vertices blend their colors in linear light and the gradient blends them as they are written.
    static constexpr int kGradientPieces = 8;

    // How far inside a piece its colors are read, so a stop where the color jumps gives each side its own.
    static constexpr float kPieceInset = 1e-4F;

    // The pieces that a box on a path splits into at most.
    static constexpr float kMostPieces = 16384.0F;

    // The corners that a rectangle has at most once two parallel lines cut it.
    static constexpr std::size_t kMaxCorners = 6;

    void begin(const text::Layout& layout, const Placement& value);
    void finish();
    void useLook(const Look& look);

    [[nodiscard]] float getAlong(float middle) const noexcept;
    [[nodiscard]] bool isOnPath(float middle) const noexcept;
    [[nodiscard]] Frame getFrame(float middle) const noexcept;
    [[nodiscard]] math::Vec3 place(math::Vec2 point, const Frame& frame) const noexcept;
    [[nodiscard]] static float getMiddle(const text::Layout::Glyph& glyph) noexcept;
    [[nodiscard]] static float getAlpha(const text::Layout::Glyph& glyph) noexcept;

    void addVertex(math::Vec3 position, math::Vec3 normal, const Corner& corner, math::Vec2 region);
    void addPolygon(std::span<const Corner> corners, const Frame& frame, math::Vec2 region);
    void addRect(const math::Rect2D& rect, const math::Rect2D& uv, math::Color color);

    // Adds a glyph at the offset, with the color, or with its gradient times the color.
    void addGlyph(const text::Layout::Glyph& glyph, const text::Layout::Look& look, const math::Rect2D& source, math::Vec2 offset, math::Color color, const std::optional<Ramp>& ramp);
    void addGlyphPiece(std::span<const Corner> corners, const GlyphPlace& placed);
    void addGradientPieces(std::span<const Corner> corners, const GlyphPlace& placed, const Ramp& ramp, math::Color color);

    // Adds the glyph in the look of its font, with an outline and a softness in pixels, drawn once more for the synthetic bold of a bitmap font.
    void addTextGlyph(const text::Layout::Glyph& glyph, const text::Layout::Look& look, float outline, float softness, math::Vec2 offset, math::Color color, const std::optional<Ramp>& ramp = std::nullopt, bool silhouette = false);
    void addEdge(const text::Layout::Glyph& glyph, const text::Layout::Look& look, const Edge& edge);
    void addColorGlyph(const text::Layout::Glyph& glyph, const text::Layout::Look& look, math::Vec2 offset, math::Color color, bool silhouette);
    void addPlainGlyphs(const text::Layout& layout, const text::Style& style, std::span<const text::ColorRun> colors, Layer layer);
    void addBoxes(const text::Layout& layout, bool underText, math::Color tint);
    void addBox(const math::Rect2D& rect, math::Color color);
    void addGlows(const text::Layout& layout);
    void addShadows(const text::Layout& layout);
    void addImages(const text::Layout& layout);
    void addOutlines(const text::Layout& layout);
    void addFills(const text::Layout& layout);

    // The outline of a letter: the one that its style names, or one that stands out from its color where the text asks for contrast and that one is too thin or too close to it.
    [[nodiscard]] Edge getEdge(const text::Layout::Look& look, const Edge& styled, math::Color fill, const std::optional<text::Gradient>& gradient) const noexcept;
    [[nodiscard]] static Ramp makeRamp(const text::Layout& layout, const text::Layout::Glyph& glyph, const text::Gradient& gradient) noexcept;

    // Cuts the polygon to the side of the line where the position along the ramp lies at or past the limit, or at or before it.
    static std::size_t cut(std::span<const Corner> corners, const Ramp& ramp, float limit, bool past, std::array<Corner, kMaxCorners>& kept) noexcept;

    // The triangles that came one after another for a batch.
    struct Piece {
        std::size_t batch = 0;
        std::uint32_t firstIndex = 0;
        std::uint32_t indexCount = 0;
    };

    // Puts the triangles of each batch together and counts them.
    void gatherPieces();

    ImageSource images;
    MeshData3D data;
    std::vector<Batch> batches;
    std::vector<Piece> pieces;
    std::vector<std::uint32_t> gathered;

    // The batch that takes the triangles now, and the first one of the layer that builds, among whose batches a look may come back.
    std::size_t openBatch = 0;
    std::size_t layerStart = 0;
    Placement placement;
    math::Vec2 origin{};
    math::Color multiplier = math::Color::white();
    float pathStart = 0.0F;
    float pathBaseline = 0.0F;
};

} // namespace haylen::graphics3d
