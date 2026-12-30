#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/2d/graphics/PolygonShape2D.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/NodeHandle.hpp"
#include "haylen/ui/input/PointerCoverage.hpp"
#include "haylen/ui/paint/Panes.hpp"

namespace haylen::ui {

// The nodes that a GUI drew in its last frame, in the order it painted them, each with the rectangle it drew at in UI units, the clip that cut it, how it takes a pointer, the node it lies in and the pane it drew in, which is the pane of the GUI or a pane of a node of its own, such as a popup or a window, that shows above every GUI. The GUI records it as it draws, into storage that the next frame reuses, so a frame that draws what the frame before it drew allocates nothing, and a hit test reads what the person saw.
class DisplayList final {
  public:
    static constexpr std::int32_t kNone = -1;

    // A node as it was drawn, or a part of a node that a press presses on its own, such as the arrow of a stepper or a row of a list, which takes the pointer for its node and wants its tap, or claims the pointer at once when the part drags, such as the knob of a slider, named by the id its node gives it, where 0 is no part. A node with a null handle, such as the cell of a collection, takes no pointer itself, and one that ignores the pointer or is disabled passes that on to every node inside it. A node whose box is a polygon takes a point only inside it, and so do its parts, and with `clipsContent` the nodes inside it that it cuts to its form.
    struct Entry {
        NodeHandle node;
        std::int32_t parent = kNone;
        std::int32_t clip = kNone;
        math::Rect2D rect;
        std::optional<Panes::Id> pane;
        PointerCoverage coverage = PointerCoverage::Pass;
        bool ignoresPointer = false;
        bool enabled = true;
        std::uint32_t part = 0;
        bool claims = false;
        std::optional<float> touchTarget{};
        std::shared_ptr<const graphics2d::PolygonShape2D> polygon{};
        bool clipsContent = false;
    };

    // What a node or a part is drawn with as it enters the list.
    struct Node {
        NodeHandle handle{};
        math::Rect2D rect;
        std::optional<Panes::Id> pane{};
        PointerCoverage coverage = PointerCoverage::Pass;
        bool ignoresPointer = false;
        bool enabled = true;
        std::uint32_t part = 0;
        bool claims = false;
        std::optional<float> touchTarget{};
        std::shared_ptr<const graphics2d::PolygonShape2D> polygon{};
        bool clipsContent = false;
    };

    // Starts the list of a frame, keeping the storage of the last one.
    void begin() noexcept;

    // A node enters before it draws what lies inside it and leaves after, so the nodes it draws in between lie in it.
    void enter(const Node& node);
    void leave() noexcept;

    // Cuts the nodes of a pane that enter until `popClip` to a rectangle in UI units, inside the clips around it in the same pane. The clips of the pane of the GUI never cut a pane of a node, such as a popup that hangs past the area that scrolls around its control.
    void pushClip(const math::Rect2D& rect, std::optional<Panes::Id> pane);
    void popClip() noexcept;

    // Forgets every node, such as when the GUI stops drawing.
    void clear() noexcept;

    // Returns the place of the topmost node that takes a point in UI units in a pane: a node of the last frame drawn in the pane that does not ignore the pointer, whose coverage takes or blocks the pointer, which covers the point inside its clips. Nodes that pass the pointer let it through to what lies under them.
    [[nodiscard]] std::optional<std::size_t> hitTest(math::Vec2 point, std::optional<Panes::Id> pane) const;

    // Returns the place of the topmost node of a pane that covers a point as `hitTest` finds it, where the nodes that `wanted` picks count besides those that take the pointer, such as a column that waits for files.
    [[nodiscard]] std::optional<std::size_t> findCovering(math::Vec2 point, std::optional<Panes::Id> pane, core::FunctionRef<bool(const Entry&)> wanted) const;

    // Returns the place of the topmost node that takes a point in any pane of the list, where the panes of its nodes, such as a popup, lie above the pane of the GUI, which its first node drew in.
    [[nodiscard]] std::optional<std::size_t> hitTest(math::Vec2 point) const;

    // Returns the place of the node that a finger presses at a point in UI units of a pane that `covering`, the node that `hitTest` found there, leaves to a small node near it, or nothing. A node that takes the pointer and is smaller than `side`, or than the `touchTarget` of its own, takes the finger in an area of that size around its middle, inside its clips and where nothing that presses lies over it, and the nearest node wins. A node that presses keeps the finger from every node but those inside it, and `presses` tells which nodes press.
    [[nodiscard]] std::optional<std::size_t> findNear(math::Vec2 point, std::optional<Panes::Id> pane, std::optional<std::size_t> covering, float side, core::FunctionRef<bool(const Entry&)> presses) const;

    // Whether a point in UI units lies inside the clips of an entry.
    [[nodiscard]] bool isInsideClip(const Entry& entry, math::Vec2 point) const noexcept;

    // Whether a point in UI units lies inside the polygon of an entry and of every node around it that cuts it to one.
    [[nodiscard]] bool isInsidePolygons(const Entry& entry, math::Vec2 point) const;

    // The part of the rectangle of an entry that its clips show, in UI units.
    [[nodiscard]] math::Rect2D getShownRect(const Entry& entry) const noexcept;

    [[nodiscard]] std::span<const Entry> getEntries() const noexcept {
        return entries;
    }
    [[nodiscard]] bool isEmpty() const noexcept {
        return entries.empty();
    }

  private:
    // How far inside the edge of a node a finger that lands beside it presses, in UI units, so the point lies on the node.
    static constexpr float kEdgeInset = 0.5F;

    struct Clip {
        math::Rect2D rect;
        std::optional<Panes::Id> pane;
    };

    // Whether an entry lies inside another one.
    [[nodiscard]] bool isInside(std::size_t index, std::size_t outer) const noexcept;

    // The squared distance from a point to the rectangle of an entry, or nothing where the area that a finger presses around it leaves the point out.
    [[nodiscard]] static std::optional<float> findTouchDistance(const math::Rect2D& rect, float side, math::Vec2 point) noexcept;

    // The innermost entry of a node at the place of the node that lies nearest to a point.
    [[nodiscard]] std::size_t findNearestPart(std::size_t node, math::Vec2 point) const;

    // The innermost clip still open in a pane, or none.
    [[nodiscard]] std::int32_t findOpenClip(std::optional<Panes::Id> pane) const noexcept;

    std::vector<Entry> entries;
    std::vector<Clip> clips;
    std::vector<std::int32_t> openEntries;
    std::vector<std::int32_t> openClips;
};

} // namespace haylen::ui
