#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "haylen/ui/motion/Transition.hpp"
#include "haylen/ui/style/StyleBlock.hpp"
#include "haylen/ui/style/StyleLayer.hpp"

namespace haylen::ui {

class Component;
class Context;
class Gui;
class NodeEvent;

// Shows the development tools what the GUIs hold: the tree of a GUI with the place, the clip, the room and the states of every node, the style of a node with the layer and the block that gave each value and the transitions in progress, the path of the focus, and the events of the last frames. While it inspects, the nodes record where they draw and the events they report, and while the layout bounds show, every GUI draws the bounds, the margins, the paddings and the clips of its nodes over itself, so a UI that nobody inspects pays nothing. One inspector serves the screen and every surface of the UI.
class GuiInspector final {
  public:
    // The events that the log keeps, the newest ones.
    static constexpr std::size_t kEventLimit = 200;

    // A node of a GUI, after the node that holds it and one level deeper. The bounds lie where the node last drew in UI units, the clip is the part of the screen where it showed, which only a frame drawn while inspecting records, the constraints and the size are those of the last measure the node worked out, and the details are what the kind adds, such as the view of a native view. The kind and the id stay valid while the node lives.
    struct Node {
        std::size_t depth = 0;
        std::string_view kind;
        std::string_view id;
        math::Rect2D bounds;
        std::optional<math::Rect2D> clip;
        std::optional<Constraints> constraints;
        std::optional<math::Vec2> measured;
        math::Insets margin;
        math::Insets padding;
        InteractionState states;
        bool visible = true;
        bool enabled = true;
        core::Json details = core::Json::object();
    };

    // A value of the style of a node or of a part, empty for the node, as the layer that set it writes it: the layer with its name, the variant or the class, the block of states and conditions it came from, empty for the base, and whether it applies or a later layer or block sets the key over it.
    struct StyleValue {
        std::string part;
        std::string key{};
        core::Json value{};
        StyleLayer layer = StyleLayer::Kind;
        std::string name;
        std::string block{};
        bool applied = false;
    };

    // A property of the node or of a part that moves to the style of the node, a value of every style or a style property of the kind by its name, with its transition and the seconds it moved.
    struct Motion {
        std::string part;
        std::string property;
        Transition transition;
        float elapsed = 0.0F;
    };

    // The style of a node: the states and conditions it resolved for, joined by dots, every value of every layer in the order they apply, and the transitions in progress.
    struct NodeStyle {
        std::string key;
        std::vector<StyleValue> values{};
        std::vector<Motion> motions{};
    };

    // An event a node reported while the inspector inspected: the frame of the UI, the kind and the id of the node, the name that Lua hears it by, its fields, and the item and its place for an event of a collection cell.
    struct Event {
        std::uint64_t frame = 0;
        std::string kind;
        std::string node;
        std::string name;
        core::Json value;
        std::string item;
        std::optional<std::size_t> index;
    };

    // Replaces the list by the nodes of the GUI in the order of its tree, with their margins and paddings in the direction and the theme that the nodes around them give them.
    void collectNodes(Context& context, const Gui& gui, std::vector<Node>& out) const;

    // Returns the style of a node with the origin of every value.
    [[nodiscard]] static NodeStyle inspectStyle(Context& context, const Component& node);

    // Lists the nodes from the root of the GUI to the node that holds the focus, or nothing when no node of the GUI holds it.
    static void collectFocusPath(const Gui& gui, std::vector<const Component*>& out);

    // Records where the nodes draw and the events they report.
    void setInspecting(bool value);
    [[nodiscard]] bool isInspecting() const noexcept {
        return inspecting;
    }

    // Draws the bounds, the margins, the paddings and the clips of the nodes of every GUI over it.
    void setLayoutBoundsVisible(bool value) noexcept {
        layoutBoundsVisible = value;
    }
    [[nodiscard]] bool isLayoutBoundsVisible() const noexcept {
        return layoutBoundsVisible;
    }

    // Whether the nodes record where they draw.
    [[nodiscard]] bool isRecording() const noexcept {
        return inspecting || layoutBoundsVisible;
    }

    // Starts a frame of the UI: keeps what the nodes recorded in the frame that ends for the nodes that did not draw yet, and starts the record of the next one.
    void beginFrame();

    // Records where a node draws its bounds in the units of the nodes being drawn, while it records.
    void noteDrawn(Context& context, const Component& node, const math::Rect2D& bounds);

    // Draws the layout bounds of the nodes recorded since the count that `getRecordedCount` returned as the GUI began to draw, over that GUI.
    [[nodiscard]] std::size_t getRecordedCount() const noexcept {
        return recording.size();
    }
    void drawLayoutBounds(Context& context, std::size_t first) const;

    // Adds an event that a node of the kind reported to the log while it inspects.
    void logEvent(std::string_view kind, const NodeEvent& event);
    [[nodiscard]] const std::deque<Event>& getEvents() const noexcept {
        return events;
    }
    void clearEvents() noexcept {
        events.clear();
    }

  private:
    // Where a node drew in a frame: its bounds in UI units, the part of the screen where it showed, and on the screen its margin box, its border box, its padding box and its clip.
    struct Drawn {
        const Component* node = nullptr;
        std::uint64_t frame = 0;
        std::optional<math::Rect2D> clip;
        math::Rect2D margin;
        math::Rect2D border;
        math::Rect2D content;
        std::optional<math::Rect2D> screenClip;
    };

    // The margin shades in orange, the padding in green, the border box outlines in blue and a clip that cuts a node outlines in red.
    static constexpr math::Color kMarginColor = math::Color::fromRgba8(255, 170, 51, 85);
    static constexpr math::Color kPaddingColor = math::Color::fromRgba8(102, 204, 85, 85);
    static constexpr math::Color kBorderColor = math::Color::fromRgba8(51, 153, 255, 255);
    static constexpr math::Color kClipColor = math::Color::fromRgba8(238, 51, 51, 255);
    static constexpr float kBorderWidth = 1.0F;
    static constexpr float kClipWidth = 2.0F;

    // Orders the records by their node and their frame, so the tools find the record of a node among thousands at once.
    [[nodiscard]] static bool isBefore(const Drawn* first, const Drawn* second) noexcept;
    [[nodiscard]] static const Drawn* findDrawn(std::span<const Drawn* const> records, const Component& node) noexcept;
    static void collectNode(Context& context, const Component& node, std::size_t depth, std::span<const Drawn* const> records, std::vector<Node>& out);

    // Pushes the theme and the theme roles that a node gives itself and the nodes in it, and returns how many layers the context keeps until `popStyle` takes each one off.
    [[nodiscard]] static int pushTheme(Context& context, const Component& node);
    static void collectStyleValues(Context& context, const Component& node, std::string_view part, std::vector<StyleValue>& out);
    static void addStyleBlock(const StyleBlock& block, const StyleValue& origin, std::vector<StyleValue>& out);
    static void markApplied(std::vector<StyleValue>& values);
    [[nodiscard]] static bool collectFocusPathFrom(const Component& node, std::vector<const Component*>& out);
    [[nodiscard]] static math::Rect2D outset(const math::Rect2D& rect, const math::Insets& insets) noexcept;

    bool inspecting = false;
    bool layoutBoundsVisible = false;
    std::uint64_t frame = 0;
    std::vector<Drawn> recording;
    std::vector<Drawn> recorded;
    std::deque<Event> events;
};

} // namespace haylen::ui
