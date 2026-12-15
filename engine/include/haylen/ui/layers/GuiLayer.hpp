#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/NodeHandle.hpp"
#include "haylen/ui/input/GestureArena.hpp"
#include "haylen/ui/input/GestureInterest.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/layers/Layer.hpp"

namespace haylen::ui {

class ImGuiLayer;

// The layer of the GUIs of the app, which lies over the layer of Dear ImGui and hit tests the display lists of the GUIs that showed in the last frame, from the top. A pointer that goes down on a GUI opens a gesture arena with the gestures that the nodes under it want, from the innermost node out. A node that wins the pointer at once, such as a touch control that claims it, hears every later event of the pointer until it goes up, and Dear ImGui never hears it. Every other press over what Dear ImGui drew goes on to Dear ImGui through this layer, which still answers the controls whose kinds it reads, while the arena follows the pointer and records how it ended. A pointer that slides onto a node that takes sliding pointers goes to that node until it slides off, and the mouse and a pen that hover tell the nodes under them that they enter and leave, from the common ancestor of where they were and where they are.
class GuiLayer final : public Layer {
  public:
    // How an arena ended, the GUI and node of the member that won, and the real time of the UI when it ended.
    struct Decision {
        GestureArena::Decision arena;
        std::weak_ptr<Gui> gui{};
        NodeHandle node;
        double time = 0.0;
    };

    // The decisions the layer keeps, the newest last, for the inspector and the scripts that show them.
    static constexpr std::size_t kKeptDecisions = 16;

    explicit GuiLayer(ImGuiLayer& imguiLayer);

    [[nodiscard]] int getOrder() const noexcept override {
        return kGuiOrder;
    }

    // The points of the screen in one UI unit and how long a pointer is held for a long press, which the UI sets at every frame.
    void configure(float pointsPerUnit, float longPressDuration) noexcept;

    // The UI lists the GUIs it draws in a frame between these calls, from the bottom, each with the clip it drew in and whether it took no input, and the layer hit tests them until the next frame. The end lets go of the pointers whose nodes stopped drawing in the frame.
    void beginShowing() noexcept;
    void show(const std::shared_ptr<Gui>& gui, const std::optional<math::Rect>& clip, bool inert);
    void endShowing(std::uint64_t frame);

    // Gives the pointers held still long enough to their long presses, at the real time of the UI in seconds.
    void advance(double seconds);

    [[nodiscard]] std::span<const Decision> getDecisions() const noexcept {
        return decisions;
    }

    // Lets go of every pointer and forgets the GUIs, such as when the UI stops.
    void reset() noexcept;

    bool handlePointer(const PointerEvent& event) override;
    [[nodiscard]] bool isUsingPointer(bool held) const override;
    [[nodiscard]] bool isUsingPress(const PointerEvent& down) const override;
    [[nodiscard]] bool isAnimating() const override;

  private:
    // A node of a GUI that hears a pointer.
    struct Target {
        std::weak_ptr<Gui> gui{};
        NodeHandle node;

        [[nodiscard]] bool isEmpty() const noexcept {
            return node.isNull();
        }
        [[nodiscard]] bool isSame(const Target& other) const noexcept {
            return node == other.node && !gui.owner_before(other.gui) && !other.gui.owner_before(gui);
        }
    };

    // A pointer that went down on the layer, with the nodes of the members of its arena, the node that holds it, whether that node takes sliding pointers, whether the layer took its press and whether the pointer belongs to the nodes, which Dear ImGui then never hears again.
    struct Press {
        bool active = false;
        PointerEvent::Device device = PointerEvent::Device::Mouse;
        std::uint64_t id = 0;
        std::weak_ptr<Gui> gui{};
        std::array<NodeHandle, GestureArena::kMaxMembers> members{};
        std::size_t memberCount = 0;
        Target holder{};
        bool slides = false;
        bool taken = false;
        bool native = false;
    };

    // A pointer that hovers, with the nodes it is over from the innermost out.
    struct Hover {
        bool active = false;
        PointerEvent::Device device = PointerEvent::Device::Mouse;
        std::uint64_t id = 0;
        std::weak_ptr<Gui> gui{};
        std::array<NodeHandle, Gui::kMaxDepth> path{};
        std::size_t depth = 0;
        bool taken = false;
    };

    struct Shown {
        std::weak_ptr<Gui> gui{};
        std::optional<math::Rect> clip;
        bool inert = false;
    };

    struct Hit {
        std::shared_ptr<Gui> gui;
        std::size_t entry = 0;
    };

    static constexpr std::size_t kMaxHovers = 4;

    [[nodiscard]] std::optional<Hit> findHit(math::Vec2 point) const;
    [[nodiscard]] Press* findPress(PointerEvent::Device device, std::uint64_t id) noexcept;
    [[nodiscard]] Hover* findHover(PointerEvent::Device device, std::uint64_t id) noexcept;

    // Returns the innermost node under a point that takes sliding pointers, or an empty target.
    [[nodiscard]] Target findSlideTarget(const PointerEvent& event) const;

    bool press(const PointerEvent& event);
    bool move(const PointerEvent& event);
    bool end(const PointerEvent& event);

    // Hands an event that no node holds to Dear ImGui where it drew in the last frame, and returns whether it took it.
    bool passOn(const PointerEvent& event);

    // Moves a pointer that slides onto or off a node that takes sliding pointers.
    void slide(Press& record, const PointerEvent& event);

    // Hands an event to the node of a target, and returns false once the node lets the pointer go or is gone.
    bool deliver(const Target& target, const PointerEvent& event);

    // Tells the nodes that a hovering pointer left and entered that it did, from the common ancestor of the nodes it was over and the nodes it is over.
    void hover(const PointerEvent& event, bool taken);
    void leaveHover(Hover& record, const PointerEvent& event);

    // Adds the gestures that a node wants to the members of an arena from a count of members, and returns the new count.
    std::size_t addMembers(const GestureInterest& interest, NodeHandle node, std::size_t count);

    // Keeps the decisions the arena made since the last call, with the node of the member that won each one.
    void collectDecisions(double time);

    ImGuiLayer& below;
    GestureArena arena;
    std::vector<Shown> shown;
    std::array<Press, GestureArena::kMaxPointers> presses{};
    std::array<Hover, kMaxHovers> hovers{};
    std::vector<Decision> decisions;
    std::array<GestureArena::Member, GestureArena::kMaxMembers> members{};
    std::array<NodeHandle, GestureArena::kMaxMembers> memberNodes{};
    std::array<NodeHandle, Gui::kMaxDepth> path{};
};

} // namespace haylen::ui
