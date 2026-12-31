#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

// Panes beside each other, or stacked along a vertical axis, with a handle between each two that the person drags with the mouse or a finger, or moves with the arrows while it has the focus. Each pane takes its share of the room that the handles leave, and never less than its minimum size while the room holds them all. Under its collapse width the splitter shows its first pane alone, and the navigation stack of that pane moves between the screens of the panes.
class Splitter final : public Component {
  public:
    // How the panes follow each other: side by side, or one above the other.
    enum class Axis : std::uint8_t {
        Horizontal,
        Vertical,
    };

    // How a handle draws: a line between the panes, or a line with a grip in its middle that shows a finger where to drag.
    enum class Handle : std::uint8_t {
        Line,
        Grip,
    };

    // The shares of the panes once the person moved a handle, which add up to 1.
    struct Resized {
        static constexpr std::string_view kName = "resize";

        std::vector<float> sizes;

        static void describe(core::TypeBuilder<Resized>& type) {
            type.name("SplitterResized").category(core::TypeDescriptor::Category::Event).field<&Resized::sizes>("sizes");
        }
    };

    // The splitter shows its first pane alone from the next frame on, or every pane again, so the navigation of the app moves its screens in the frame the panes change.
    struct Collapsed {
        static constexpr std::string_view kName = "collapse";

        bool collapsed = false;

        static void describe(core::TypeBuilder<Collapsed>& type) {
            type.name("SplitterCollapsed").category(core::TypeDescriptor::Category::Event).field<&Collapsed::collapsed>("collapsed");
        }
    };

    static void describe(KindBuilder<Splitter>& builder);

    // The arrows along the axis move the handle with the focus, and the arrows across it pick the handle before or after it while there is one.
    [[nodiscard]] bool usesFocusDirection(FocusDirection direction) const noexcept override;
    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return kUnlimitedChildren;
    }

  protected:
    [[nodiscard]] bool takesFocusRequests() const noexcept override {
        return true;
    }
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;
    void writeDefaultStyle(Context& context, ComponentStyle& style) const override;

  private:
    // The handle that a press holds, with the place along the axis where the press went down and the lengths of the panes on both sides of the handle then.
    struct Drag {
        std::size_t handle = 0;
        float start = 0.0F;
        float before = 0.0F;
        float after = 0.0F;
        bool moved = false;
    };

    // The share of the room that a press of an arrow moves a handle by.
    static constexpr float kFocusStep = 0.05F;
    static constexpr std::size_t kMaxPanes = 64;
    static constexpr double kMaxLength = 100000.0;

    void readSizes(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeSizes(std::string_view name) const;
    void readMinSizes(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeMinSizes(std::string_view name) const;

    [[nodiscard]] bool isVertical() const noexcept {
        return axis == Axis::Vertical;
    }
    [[nodiscard]] Component* findFirstPane() const;
    [[nodiscard]] float getMinSize(const Component& pane, std::size_t index) const;

    // The weight of a pane among the shares of `sizes`, where a pane past the end of the list weighs the fallback, the average of the list.
    [[nodiscard]] float getWeight(std::size_t index, float fallback) const noexcept;
    [[nodiscard]] static bool isLength(const core::Json& value);

    // Shares the room along the axis that the handles leave among the panes into `lengths`, in whole units, each pane at least its minimum size while the room holds every minimum.
    void shareRoom(Context& context, float span);

    // The rectangle along the gutter of a handle, of the thickness across the axis, centered on the gutter.
    [[nodiscard]] math::Rect2D getHandleRect(Context& context, const math::Rect2D& bounds, std::size_t index, float thickness) const;

    // The distance of a point from the start of the splitter along its axis, which a right to left UI counts from the right.
    [[nodiscard]] float getAlong(Context& context, const math::Rect2D& bounds, math::Vec2 point) const;

    // Gives the pane before a handle a length within the minimum sizes of the two panes it splits, out of the length of both, keeps the shares of the other panes and returns whether the handle moved.
    bool moveHandle(std::size_t index, float before, float pair);
    void storeShares();

    static void drawPane(Context& context, Component& pane);
    void followHandles(Context& context, const math::Rect2D& bounds);
    void followFocus(Context& context);

    // Announces the collapse or the expansion that the width of the last layout asks for, and applies it in the next frame.
    void announceCollapse(Context& context);
    void settleCollapse(const Context& context);

    std::vector<float> sizes;
    std::vector<float> minSizes;
    Axis axis = Axis::Horizontal;
    std::optional<float> collapse;
    Handle handleLook = Handle::Line;

    // The lengths and the minimum sizes of the panes along the axis of the last layout and the panes that their minimum size holds, kept so a layout reuses their storage.
    std::vector<float> lengths;
    std::vector<float> minimums;
    std::vector<bool> held;
    std::optional<Drag> drag;
    std::size_t focusedHandle = 0;
    std::size_t handleCount = 0;
    bool focusMoved = false;
    bool rightToLeft = false;

    // The pixels of the screen in a UI unit along the panes, which a handle moves by.
    float pixelDensity = 1.0F;

    // Whether the first pane shows alone, whether the width of the last layout asks for it, and the frame that announced a change with the state it changes to.
    bool collapsed = false;
    bool compact = false;
    std::optional<std::uint64_t> announcedFrame;
    bool announcedCollapsed = false;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::Splitter::Axis> : EnumTable<haylen::ui::Splitter::Axis> {
    static constexpr std::array<Entry, 2> kNames{{
        {"horizontal", Value::Horizontal},
        {"vertical", Value::Vertical},
    }};
};

template <> struct EnumNames<haylen::ui::Splitter::Handle> : EnumTable<haylen::ui::Splitter::Handle> {
    static constexpr std::array<Entry, 2> kNames{{
        {"line", Value::Line},
        {"grip", Value::Grip},
    }};
};

} // namespace haylen::core
