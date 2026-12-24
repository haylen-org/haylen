#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/2d/graphics/Filter2D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/Scroller.hpp"

namespace haylen::ui {

// Shows an image to look at closely, such as a texture, a render target or a file that a tool previews. The image fits the view at a zoom of 1 and grows around the place under the pointer as the wheel or the trackpad zooms in, or around the middle of two fingers that pinch it, the mouse drags it and a finger moves it while it is larger than the view, the arrow keys move it, and the view reports the pixel of the image under the pointer with its color. A checkerboard or a color of the app shows through the transparent parts, and the channels red, green, blue and alpha show one at a time as gray.
class ImageView final : public Component {
  public:
    // How the image fits the view at a zoom of 1: whole inside it, or filling it with what spills over hidden.
    enum class Fit : std::uint8_t {
        Contain,
        Cover,
    };

    // The channels that the view shows: every one, or one of them alone as gray, where the alpha shows opaque parts white over what shows through.
    enum class Channel : std::uint8_t {
        All,
        Red,
        Green,
        Blue,
        Alpha,
    };

    // The zoom that the person chose with the wheel, the trackpad or two fingers.
    struct Zoomed {
        static constexpr std::string_view kName = "zoom";

        double zoom = 1.0;

        static void describe(core::TypeBuilder<Zoomed>& type) {
            type.name("ImageViewZoomed").category(core::TypeDescriptor::Category::Event).field<&Zoomed::zoom>("zoom");
        }
    };

    // The pixel of the image under the pointer, counted from 0 at the top left corner, whenever the pointer moves onto another one, with its straight color written as `#AARRGGBB`, or an empty text when the device could not read it. The color comes from the pixels on the CPU while the app keeps the image loaded as an `image` asset, and otherwise back from the GPU a frame or more later, which `delayed` marks.
    struct Pointed {
        static constexpr std::string_view kName = "pixel";

        int x = 0;
        int y = 0;
        std::string color;
        bool delayed = false;

        static void describe(core::TypeBuilder<Pointed>& type) {
            type.name("ImageViewPointed").category(core::TypeDescriptor::Category::Event).field<&Pointed::x>("x").field<&Pointed::y>("y").field<&Pointed::color>("color").field<&Pointed::delayed>("delayed");
        }
    };

    static constexpr double kMaxZoom = 64.0;

    static void describe(KindBuilder<ImageView>& builder);

    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }
    [[nodiscard]] bool usesFocusDirection(FocusDirection direction) const noexcept override;
    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;
    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    void completeProperties(const PropertyReader& reader) override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;

  private:
    // How far the wheel travels in UI units to double the zoom, the share of the view that an arrow key moves the image by, and the side of a square of the checkerboard.
    static constexpr double kZoomDoubling = 120.0;
    static constexpr float kKeyStep = 0.1F;
    static constexpr float kCheckerSize = 8.0F;
    // The largest side in pixels that a vector image rasterizes at for the view.
    static constexpr float kMaxRaster = 4096.0F;

    // The UI units that one pixel of the image takes at the zoom.
    [[nodiscard]] float getScale(const math::Rect2D& bounds) const noexcept;
    // Where the image lies in the view, with its point `center` in the middle of the view.
    [[nodiscard]] math::Rect2D getShown(const math::Rect2D& bounds) const noexcept;
    // The point of the image under a point of the view.
    [[nodiscard]] math::Vec2 toImage(const math::Rect2D& bounds, math::Vec2 point) const noexcept;

    // Whether the image spills over the view across and down.
    [[nodiscard]] bool isLargerAcross(const math::Rect2D& bounds) const noexcept;
    [[nodiscard]] bool isLargerDown(const math::Rect2D& bounds) const noexcept;

    void followZoom(Context& context, const math::Rect2D& bounds);
    void followPinch(Context& context, const math::Rect2D& bounds);
    void followFinger(Context& context, const math::Rect2D& bounds);
    void followDrag(const math::Rect2D& bounds);
    void followPointer(Context& context, const math::Rect2D& bounds);
    void reportPixel(Context& context);
    void followKeys(Context& context, const math::Rect2D& bounds, FocusDirection direction);
    // Changes the zoom and keeps the point of the image under `anchor`, a point of the view, where it was.
    void zoomAround(const math::Rect2D& bounds, double value, math::Vec2 anchor);
    // Moves the image so its point `point` lies under `place`, a point of the view.
    void placeAt(const math::Rect2D& bounds, math::Vec2 point, math::Vec2 place);
    void paintBehind(Painter& painter, math::Vec2 origin, const math::Rect2D& area) const;
    static void paintChecker(Painter& painter, math::Vec2 origin, const math::Rect2D& area);
    // The color matrix that shows the channel as gray.
    [[nodiscard]] graphics2d::Filter2D::ColorMatrix getChannelMatrix() const noexcept;
    // Keeps the image over the whole view along each axis it is larger than the view, and in its middle along the others.
    void keepInView(const math::Rect2D& bounds) noexcept;

    std::string image;
    Fit fit = Fit::Contain;
    Channel channel = Channel::All;
    double zoom = 1.0;
    std::optional<math::Color> background;
    TextValue text;

    // The size of the image in its pixels, the point of the image in the middle of the view, and the zoom and the place that the paint was recorded for.
    math::Vec2 natural;
    std::optional<math::Vec2> center;

    // The first and the last place that the point in the middle of the view takes at this zoom, past which the image has nothing more to show.
    math::Vec2 firstCenter;
    math::Vec2 lastCenter;
    double paintedZoom = 1.0;
    math::Vec2 paintedCenter;

    // The zoom that the wheel shows, and where a drag held the image in the last frame.
    Scroller zoomWheel;
    double wheelZoom = 1.0;
    std::optional<math::Vec2> zoomAnchor;
    std::optional<math::Vec2> grabbed;
    std::optional<math::Vec2> pointed;
    std::optional<Pointed> answered;

    // Where the two fingers of a pinch were in the last frame, and whether the first finger down landed on the view and moves the image.
    std::optional<std::array<math::Vec2, 2>> pinched;
    bool fingerPressed = false;
    bool fingerDragging = false;

    // Where the view drew last, which tells the gestures of a press before the frame draws.
    math::Rect2D viewBounds;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::ImageView::Fit> : EnumTable<haylen::ui::ImageView::Fit> {
    static constexpr std::array<Entry, 2> kNames{{{"contain", Value::Contain}, {"cover", Value::Cover}}};
};

template <> struct EnumNames<haylen::ui::ImageView::Channel> : EnumTable<haylen::ui::ImageView::Channel> {
    static constexpr std::array<Entry, 5> kNames{{{"all", Value::All}, {"red", Value::Red}, {"green", Value::Green}, {"blue", Value::Blue}, {"alpha", Value::Alpha}}};
};

} // namespace haylen::core
