#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/ScrollPhysics.hpp"
#include "haylen/ui/ScrollSnap.hpp"
#include "haylen/ui/Scrollbar.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/ScrollFade.hpp"
#include "ui/ScrollFinger.hpp"
#include "ui/Scroller.hpp"

namespace haylen::ui {

// Shows one child in an area that scrolls up and down or sideways. The wheel, a finger dragging the content and the scroll bar that the app asks for scroll it, with the motion of a `Scroller`, the focus scrolls to the focused control, the directions scroll what lies between the controls, the command `scrollTo` scrolls to an offset or to a node inside it, which every scroll around it brings into view too, and with snapping it settles on the start of the nearest item of its child. While the child is longer than the area, a bar that the app asks for takes a lane of its own beside it, and a scroll that fills stretches a shorter child to the length of the area.
class Scroll final : public Component {
  public:
    enum class Axis : std::uint8_t {
        Vertical,
        Horizontal,
    };

    enum class Align : std::uint8_t {
        Nearest,
        Start,
        Center,
        End,
    };

    // The content came to rest, at its offset.
    struct ScrollEnded {
        static constexpr std::string_view kName = "scrollEnd";

        float offset = 0.0F;

        static void describe(core::TypeBuilder<ScrollEnded>& type) {
            type.name("ScrollEnded").category(core::TypeDescriptor::Category::Event).field<&ScrollEnded::offset>("offset");
        }
    };

    static void describe(KindBuilder<Scroll>& builder);

    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return 1;
    }
    void command(Context& context, std::string_view name, const core::Json& arguments) override;
    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

    // The area keeps the pointer from what lies under it, and a finger drags its content along its axis while its content is longer than the area.
    [[nodiscard]] PointerCoverage getPointerCoverage() const noexcept override {
        return PointerCoverage::Block;
    }
    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;

  protected:
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) override;
    void render(Context& context, const math::Rect2D& bounds) override;

    // The bar paints over the content as the highlight of the node, so a bar that moves with the content or lights under the pointer records nothing else.
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;
    void saveKeptState(NodeStateStore::State& state) const override {
        state.scrollOffset = scroller.getOffset();
    }
    void restoreKeptState(const NodeStateStore::State& state) override {
        restoredOffset = state.scrollOffset;
    }

  private:
    // A scroll the app asked for, to an offset from the start of the content or to a node inside the scroll, which follows the node while it moves and ends when the player scrolls.
    struct Request {
        std::optional<float> offset;
        std::string node;
        Align align = Align::Nearest;
        bool animated = true;
    };

    static constexpr float kSnapDelay = 0.12F;
    static constexpr double kSettleDistance = 0.5;

    [[nodiscard]] bool isHorizontal() const noexcept {
        return axis == Axis::Horizontal;
    }

    // Whether the scroll runs sideways in a right-to-left UI, where its content starts at the right end.
    [[nodiscard]] bool isMirrored(const Context& context) const noexcept;
    [[nodiscard]] math::Rect2D place(const LayoutContext& layout, Component& child, math::Vec2 size, const math::Rect2D& view) const;

    void followReveal(const Context& context);
    void settle();

    // Sends the content that a finger let go in this frame to the place where it lands.
    void landRelease();

    // Lists the places that the content lands on, measured from its start, where the layout placed the items of the child in a view of the length.
    void listSnapPoints(const Component& child, float view, bool mirrored);

    // The place nearest to an offset, and the next one from the offset of the content in a direction, below zero toward the start and above it toward the end.
    [[nodiscard]] double findSnapPoint(double offset) const;
    [[nodiscard]] double findNextSnapPoint(int direction) const;

    // Tells the listeners that the content started to move, where it is and that it rests, at most once per frame each.
    void report(Context& context);

    [[nodiscard]] Request readRequest(const core::Json& arguments) const;

    [[nodiscard]] static const Component* findNode(const Component& root, std::string_view nodeId);

    // Returns the offset a request scrolls to, or nothing while its node does not show.
    [[nodiscard]] std::optional<double> findTarget(const Request& value, math::Vec2 origin, double view, bool mirrored) const;

    // The rows of the area as they show, which tell where its edges fade.
    [[nodiscard]] ScrollFade::Rows getRows(const Component& child, const math::Rect2D& box, math::Vec2 translation) const;

    bool scrollbarShown = false;
    Axis axis = Axis::Vertical;

    // Whether the bar takes its lane, and the box the lane leaves for the content, in the coordinates of the layout, where the child lies at the start of its content.
    bool overflowing = false;
    math::Rect2D contentBox;
    ScrollSnap snap = ScrollSnap::None;
    std::optional<ScrollPhysics> physics;
    bool penScrolls = true;
    bool fill = false;
    float idle = 0.0F;
    Scroller scroller;

    // Whether the content moved in the last frame, and the offset that it had then.
    bool moving = false;
    std::optional<double> reportedOffset;

    // The place of the scroll of the node that this one replaced, which it scrolls to once it knows how far it scrolls.
    std::optional<double> restoredOffset;
    ScrollFinger finger;
    std::vector<float> points;
    std::optional<Request> request;

    // How far the content still moves to bring the node of the request into view, from where it drew in the last frame.
    math::Vec2 ahead;
    Scrollbar scrollbar;
    Scrollbar::Look barLook{.alpha = 0.0F};
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::Scroll::Axis> : EnumTable<haylen::ui::Scroll::Axis> {
    static constexpr std::array<Entry, 2> kNames{{{"vertical", Value::Vertical}, {"horizontal", Value::Horizontal}}};
};

template <> struct EnumNames<haylen::ui::Scroll::Align> : EnumTable<haylen::ui::Scroll::Align> {
    static constexpr std::array<Entry, 4> kNames{{
        {"nearest", Value::Nearest},
        {"start", Value::Start},
        {"center", Value::Center},
        {"end", Value::End},
    }};
};

} // namespace haylen::core
