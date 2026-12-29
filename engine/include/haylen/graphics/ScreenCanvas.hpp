#pragma once

#include <string_view>

#include "haylen/graphics/BlendMode.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::text {
class FontFamily;
struct Style;
} // namespace haylen::text

namespace haylen::graphics {

// Draws on the screen in the design units of its visible area, for the parts of the engine that know no dimension, such as the error screen, the update screen, the compact statistics and the progress of a hold, and the parts of plugins that draw on the screen alike. The renderer of the screen, the 2D renderer of the engine or the renderer of a plugin, implements it, and every draw lands in the canvas that `begin` opened, in the order the calls come.
class ScreenCanvas {
  public:
    // A canvas of the screen reaches the screen by its order, lowest first, among the canvases and views of the frame.
    struct Options {
        int order = 0;
    };

    // A rectangle with corners rounded by a radius, filled with a color and with a border inside it.
    struct Panel {
        math::Rect2D bounds{};
        float radius = 0.0F;
        math::Color color = math::Color::white();
        float borderWidth = 0.0F;
        math::Color borderColor = math::Color::transparent();
    };

    ScreenCanvas() = default;
    virtual ~ScreenCanvas() = default;

    ScreenCanvas(const ScreenCanvas&) = delete;
    ScreenCanvas& operator=(const ScreenCanvas&) = delete;

    // Opens a canvas of the screen over what the frame drew before, which the draws after it go into.
    virtual void begin(const Options& options) = 0;

    // The visible area of the screen in design units, which the canvas covers.
    [[nodiscard]] virtual math::Rect2D getBounds() const = 0;

    virtual void drawRect(const math::Rect2D& rect, math::Color color) = 0;

    // Draws the outline of a rectangle inside it, of the thickness in design units.
    virtual void drawRectOutline(const math::Rect2D& rect, float thickness, math::Color color) = 0;
    virtual void drawLine(math::Vec2 from, math::Vec2 to, float thickness, math::Color color) = 0;
    virtual void drawPanel(const Panel& panel) = 0;

    // Draws a progress bar as a pill over its track, whose fill starts as a dot as wide as the track is tall, so both keep round ends, and stops at the end of the track. Nothing fills at a fraction of 0.
    void drawProgress(const math::Rect2D& track, float fraction, math::Color trackColor, math::Color fillColor);

    // Draws text with the family in the style, with its anchor at the position.
    virtual void drawText(text::FontFamily& family, std::string_view content, math::Vec2 position, const text::Style& style) = 0;

    // Draws the whole texture stretched over the area with the blend, multiplied by the color, such as an image of the frame that a capture holds faded by its alpha.
    virtual void drawImage(const Texture& texture, const math::Rect2D& area, BlendMode::Type blend, math::Color color) = 0;

    // Keeps the draws that follow inside a rectangle until the matching `popClip`.
    virtual void pushClip(const math::Rect2D& rect) = 0;
    virtual void popClip() = 0;
};

} // namespace haylen::graphics
