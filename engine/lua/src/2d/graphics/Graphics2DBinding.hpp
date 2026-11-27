#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/MeshVertex.hpp"
#include "haylen/2d/graphics/PartColors.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape.hpp"
#include "haylen/2d/graphics/SpriteData.hpp"
#include "haylen/2d/graphics/SpriteInstance.hpp"
#include "haylen/2d/lighting/Occluder.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Vec2.hpp"

struct lua_State;

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::Shape::Kind> {
    static std::optional<haylen::graphics2d::Shape::Kind> fromName(std::string_view name) {
        return haylen::graphics2d::Shape::kindFromName(name);
    }
    static std::string_view name(haylen::graphics2d::Shape::Kind value) {
        return haylen::graphics2d::Shape::kindName(value);
    }
};

class FloatBuffer;
} // namespace haylen::core

namespace haylen::text {
class Font;
}

namespace haylen::lua::graphics2d {

// Installs `haylen.graphics2d` with the canvases, captures and draw functions of the 2D renderer, and the `Sprite`, `SpriteBatch`, `StaticSpriteBatch`, `Camera`, `Parallax`, `NineSlice`, `Material` and `RichText` classes.
class Graphics2DBinding final {
  public:
    static void install(lua_State* L);

    [[nodiscard]] static haylen::graphics2d::Renderer2D::CanvasOptions readCanvasOptions(lua_State* L, int index);

    // Reads the value on top of the stack into the field of the shape that the option names, one of the options of `drawShape`.
    static void readShapeField(lua_State* L, std::string_view key, haylen::graphics2d::Shape& shape);

  private:
    static constexpr std::array<std::string_view, 7> kCanvasFields{"sort", "order", "visibilityMask", "ambientLight", "clear", "postProcess", "debugDrawings"};
    static constexpr std::array<std::string_view, 5> kFadeFields{"length", "left", "top", "right", "bottom"};
    static constexpr std::array<std::string_view, 8> kImageBlendFields{"pattern", "progress", "center", "cellSize", "blockSize", "color", "reversed", "angle"};
    static constexpr std::array<std::string_view, 22> kPostProcessFields{"tint", "saturation", "brightness", "contrast", "vignetteStrength", "vignetteRadius", "vignetteSoftness", "fade", "distortion", "chromaticAberration", "pixelate", "blur", "bloomStrength", "bloomThreshold", "bloomRadius", "colorLut", "colorLutStrength", "colorVision", "correctColorVision", "grain", "dither", "materials"};
    static constexpr std::array<std::string_view, 4> kMetaballFields{"color", "outlineColor", "outlineWidth", "threshold"};
    static constexpr std::array<std::string_view, 1> kMeshFields{"fadeEdges"};
    static constexpr std::array<std::string_view, 4> kDrawFields{"scaleX", "scaleY", "partColors", "effect"};
    static constexpr std::array<std::string_view, 4> kNineSliceFields{"source", "borders", "pieces", "fill"};
    static constexpr std::array<std::string_view, 1> kCaptureFields{"clear"};
    static constexpr std::array<std::string_view, 1> kNineSliceDrawFields{"borderScale"};
    static constexpr std::array<std::string_view, 4> kPointFields{"radius", "color", "colors", "count"};
    static constexpr std::array<std::string_view, 10> kShapeFields{"kind", "radius", "rotation", "startAngle", "sweep", "color", "texture", "borderWidth", "borderColor", "softness"};
    static constexpr std::array<std::string_view, 15> kVectorFields{"x", "y", "width", "height", "scaleX", "scaleY", "pivotX", "pivotY", "rotation", "tilt", "color", "flash", "flipHorizontal", "flipVertical", "flipDiagonal"};

    [[nodiscard]] static haylen::graphics2d::Renderer2D& getRenderer(lua_State* L);
    [[nodiscard]] static haylen::graphics2d::PostProcess readPostProcess(lua_State* L, int post);

    // Reads the name of a color vision on top of the stack.
    [[nodiscard]] static haylen::graphics2d::PostProcess::ColorVision readColorVision(lua_State* L);

    // Kept from draw to draw on the frame thread, so the lists of points, colors, outlines, vertices and sprites that a frame draws allocate nothing once they have grown.
    inline static std::vector<haylen::math::Vec2> pointScratch;
    inline static std::vector<haylen::math::Color> colorScratch;
    inline static std::vector<std::uint32_t> countScratch;
    inline static std::vector<haylen::graphics2d::MeshVertex> meshVertices;
    inline static std::vector<std::uint32_t> meshIndices;
    inline static std::vector<haylen::graphics2d::SpriteInstance> batchSprites;
    inline static std::vector<haylen::graphics2d::PartColors> batchPartColors;
    inline static std::vector<haylen::graphics2d::SpriteData> batchData;
    inline static haylen::lighting2d::Occluder occluderScratch;

    // Returns the font at the index, or the default font of the engine where the argument is nil.
    [[nodiscard]] static haylen::text::Font& fontArgument(lua_State* L, int index);

    // Assigns every field of the options table at index to the userdata on top of the stack through its properties, so each one is validated like a later assignment.
    static void assignFields(lua_State* L, int options);
    static void readRadii(lua_State* L, std::array<float, 4>& radii);

    static int newSprite(lua_State* L);
    static int newSpriteBatch(lua_State* L);
    static int newCamera(lua_State* L);
    static int newNineSlice(lua_State* L);
    static int newParallax(lua_State* L);
    static int blendCameras(lua_State* L);

    static int beginWorld(lua_State* L);
    static int beginScreen(lua_State* L);
    static int beginTarget(lua_State* L);
    static int beginCapture(lua_State* L);
    static int endCapture(lua_State* L);

    static int draw(lua_State* L);
    static int drawVector(lua_State* L);
    static int drawBatch(lua_State* L);
    static int drawBufferBatch(lua_State* L, std::span<const haylen::graphics::Texture> textures, const haylen::core::FloatBuffer& buffer);
    static int drawStatic(lua_State* L);
    static int drawRect(lua_State* L);
    static int drawRectOutline(lua_State* L);
    static int drawLine(lua_State* L);
    static int drawCircle(lua_State* L);
    static int drawEllipse(lua_State* L);
    static int drawPoints(lua_State* L);
    static int drawRing(lua_State* L);
    static int drawArc(lua_State* L);
    static int drawShape(lua_State* L);
    static int drawPolygon(lua_State* L);
    static int drawPolyline(lua_State* L);
    static int drawMesh(lua_State* L);
    static int drawText(lua_State* L);
    static int measureText(lua_State* L);
    static int drawNineSlice(lua_State* L);
    static int drawLight(lua_State* L);
    static int drawOccluder(lua_State* L);
    static int drawMetaballs(lua_State* L);
    static int drawImageBlend(lua_State* L);
    static int pushClip(lua_State* L);
    static int popClip(lua_State* L);
    static int pushFade(lua_State* L);
    static int popFade(lua_State* L);
    static int pushLayerOffset(lua_State* L);
    static int popLayerOffset(lua_State* L);

    static int stats(lua_State* L);
    static int drawn(lua_State* L);
    static int canvasBounds(lua_State* L);
    static int canvasUnitSize(lua_State* L);
    static int canvasLit(lua_State* L);
    static int capturing(lua_State* L);
    static int lightTexture(lua_State* L);
    static int hdrLighting(lua_State* L);
    static int defaultFont(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::graphics2d
