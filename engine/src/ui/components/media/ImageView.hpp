#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/Scroller.hpp"

namespace haylen::ui {

// Shows an image to look at closely, such as a texture, a render target or a file that a tool previews. The image fits the view at a zoom of 1 and grows around the place under the pointer as the wheel or the trackpad zooms in, a press drags it while it is larger than the view, the arrow keys move it, and the view reports the pixel of the image under the pointer. The channels red, green and blue show one at a time.
class ImageView final : public Component {
  public:
    // How the image fits the view at a zoom of 1: whole inside it, or filling it with what spills over hidden.
    enum class Fit : std::uint8_t {
        Contain,
        Cover,
    };

    // The channels that the view shows: every one, or one of the colors alone.
    enum class Channel : std::uint8_t {
        All,
        Red,
        Green,
        Blue,
    };

    // The zoom that the person chose with the wheel, the trackpad or the keys.
    struct Zoomed {
        static constexpr std::string_view kName = "zoom";

        double zoom = 1.0;

        static void describe(core::TypeBuilder<Zoomed>& type) {
            type.name("ImageViewZoomed").category(core::TypeDescriptor::Category::Event).field<&Zoomed::zoom>("zoom");
        }
    };

    // The pixel of the image under the pointer, counted from 0 at the top left corner, whenever the pointer moves onto another one.
    struct Pointed {
        static constexpr std::string_view kName = "pixel";

        int x = 0;
        int y = 0;

        static void describe(core::TypeBuilder<Pointed>& type) {
            type.name("ImageViewPointed").category(core::TypeDescriptor::Category::Event).field<&Pointed::x>("x").field<&Pointed::y>("y");
        }
    };

    static constexpr double kMaxZoom = 64.0;

    static void describe(KindBuilder<ImageView>& builder);

    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }
    [[nodiscard]] bool usesFocusDirection(FocusDirection) const noexcept override {
        return zoom > 1.0;
    }
    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;
    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;

  private:
    // How far the wheel travels in UI units to double the zoom, and the share of the view that an arrow key moves the image by.
    static constexpr double kZoomDoubling = 120.0;
    static constexpr float kKeyStep = 0.1F;
    // The largest side in pixels that a vector image rasterizes at for the view.
    static constexpr float kMaxRaster = 4096.0F;

    // The UI units that one pixel of the image takes at the zoom.
    [[nodiscard]] float getScale(const math::Rect2D& bounds) const noexcept;
    // Where the image lies in the view, with its point `center` in the middle of the view.
    [[nodiscard]] math::Rect2D getShown(const math::Rect2D& bounds) const noexcept;
    // The point of the image under a point of the view.
    [[nodiscard]] math::Vec2 toImage(const math::Rect2D& bounds, math::Vec2 point) const noexcept;

    void followZoom(Context& context, const math::Rect2D& bounds);
    void followDrag(const math::Rect2D& bounds);
    void followPointer(Context& context, const math::Rect2D& bounds);
    void followKeys(Context& context, const math::Rect2D& bounds, FocusDirection direction);
    // Changes the zoom and keeps the point of the image under `anchor`, a point of the view, where it was.
    void zoomAround(const math::Rect2D& bounds, double value, math::Vec2 anchor);
    // Keeps the image over the whole view along each axis it is larger than the view, and in its middle along the others.
    void keepInView(const math::Rect2D& bounds) noexcept;

    std::string image;
    Fit fit = Fit::Contain;
    Channel channel = Channel::All;
    double zoom = 1.0;
    TextValue text;

    // The size of the image in its pixels, the point of the image in the middle of the view, and the zoom and the place that the paint was recorded for.
    math::Vec2 natural;
    std::optional<math::Vec2> center;
    double paintedZoom = 1.0;
    math::Vec2 paintedCenter;

    // The zoom that the wheel shows, and where a drag held the image in the last frame.
    Scroller zoomWheel;
    double wheelZoom = 1.0;
    std::optional<math::Vec2> zoomAnchor;
    std::optional<math::Vec2> grabbed;
    std::optional<math::Vec2> pointed;

    // Where the view drew last, which tells the gestures of a press before the frame draws.
    math::Rect2D drawnBounds;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::ImageView::Fit> : EnumTable<haylen::ui::ImageView::Fit> {
    static constexpr std::array<Entry, 2> kNames{{{"contain", Value::Contain}, {"cover", Value::Cover}}};
};

template <> struct EnumNames<haylen::ui::ImageView::Channel> : EnumTable<haylen::ui::ImageView::Channel> {
    static constexpr std::array<Entry, 4> kNames{{{"all", Value::All}, {"red", Value::Red}, {"green", Value::Green}, {"blue", Value::Blue}}};
};

} // namespace haylen::core
