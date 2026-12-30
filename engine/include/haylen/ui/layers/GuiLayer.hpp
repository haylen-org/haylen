#pragma once

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

#include "haylen/core/EnumNames.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Controls.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/input/PressCounter.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/NavigationInput.hpp"
#include "haylen/ui/NodeHandle.hpp"
#include "haylen/ui/input/GestureArena.hpp"
#include "haylen/ui/input/GestureInterest.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/input/PointerFrame.hpp"
#include "haylen/ui/input/PointerRegion.hpp"
#include "haylen/ui/layers/Layer.hpp"
#include "haylen/ui/paint/Panes.hpp"

namespace haylen::ui {

class Backend;
class FocusNavigator;
class InputContext;
class InputRouter;

// The layer of the GUIs of the app, which owns the input of the backend of the UI, so the backend hears every event that reaches the layer once, and hit tests what the GUIs drew in the last frame, from the top, in the pane that the pointer is over, so a popup or a sheet takes the pointer from the GUIs under it. A pointer that goes down on a GUI opens a gesture arena with the gestures that the nodes under it want, from the innermost node out, and the areas of the UI that are no node, such as the surface of a sheet or a message, take the pointer through their pointer regions where they lie on top. A node that wins the pointer at once, such as a touch control or a slider that claims it, hears every later event of the pointer until it goes up. A press goes down on the innermost node that wants a press, which hears the pointer until it goes up or until the arena gives it to another member, such as an area that scrolls once the finger travels past the slop, which cancels the press. Every other pointer reaches the pointer frame of the UI, which the areas that scroll read, and the layer takes it only over what the GUIs drew, besides the play areas of the screen, where what the app shows under them, such as a panel of a 3D world, comes next. A pointer that slides onto a node that takes sliding pointers goes to that node until it slides off, and the mouse and a pen that hover tell the nodes under them that they enter and leave, from the common ancestor of where they were and where they are, and tell the innermost node which of its parts they are over. Keys, text and navigation actions go to the node with the focus and out from it to the root of its GUI, and a node that takes a key or an action that goes down hears it until it goes up. The keys and the text that no node takes reach the backend, which keeps them while a field edits.
class GuiLayer final : public Layer {
  public:
    // What makes the gestures of the nodes: how long a pointer rests for a long press in seconds, the least distance of a swipe with the longest time that it takes, which the gestures of the game share, and the points of the screen that a pointer travels before it drags.
    struct Settings {
        float longPressDuration = 0.0F;
        float swipeMinDistance = 0.0F;
        float swipeMaxDuration = 0.0F;
        float slopPoints = GestureArena::kSlopPoints;

        // The least side of what a finger presses, in UI units.
        float touchTarget = 0.0F;
    };

    // The points of the smallest control for a finger where the system names none, as the accessibility guidelines of the web ask for.
    static constexpr float kTouchTarget = 44.0F;

    // Returns the points of the smallest control for a finger, those of the system or the ones of the engine for a system that names none.
    [[nodiscard]] static float chooseTouchTarget(float told) noexcept {
        return told > 0.0F ? told : kTouchTarget;
    }

    // How an arena ended, the GUI and node of the member that won, and the real time of the UI when it ended.
    struct Decision {
        GestureArena::Decision arena;
        std::weak_ptr<Gui> gui{};
        NodeHandle node;
        double time = 0.0;
    };

    // The decisions the layer keeps, the newest last, for the inspector and the scripts that show them.
    static constexpr std::size_t kKeptDecisions = 16;

    // The node with the focus, in a GUI that the layer showed in the last frame and that takes input, or no node, and whether it hears the keys alone, without the nodes around it, as a control that edits does.
    struct Focused {
        std::shared_ptr<Gui> gui;
        Component* node = nullptr;
        bool alone = false;
    };

    // The node that takes the files that the person drags over the GUIs, or no node.
    struct FileTarget {
        std::shared_ptr<Gui> gui;
        Component* node = nullptr;
    };

    // Tells whether the UI answers a navigation action itself, such as accept while a control has the focus.
    using ActionAnswer = std::function<bool(NavigationInput::Action action)>;

    GuiLayer(Backend& uiBackend, FocusNavigator& focusNavigator);

    void setActionAnswer(ActionAnswer value) {
        actionAnswer = std::move(value);
    }

    // Whether the layers under this one hear the pointers over a play area, as the world that the app shows there does under the GUIs of the screen. A surface keeps them, since nothing of the app lies between its GUIs and what shows it.
    void setPlayAreasOpen(bool value) noexcept {
        playAreasOpen = value;
    }

    // Names the layer above this one that only hands it the input of some of its GUIs, such as the windows of the debug tools, so an action that it holds is still for the UI to answer. This layer only compares it with the holder of an action.
    void setFront(const Layer* value) noexcept {
        front = value;
    }

    // Starts the frame of the backend, where the navigation actions that a node or a layer above this one holds stay up.
    void beginFrame(float deltaSeconds, const graphics::Viewport& viewport, const input::Input& input, const NavigationInput& navigation, const InputRouter& router);

    // Whether a node or a layer above this one other than its front holds a navigation action that is down, which keeps it from the focus navigator.
    [[nodiscard]] bool isActionTaken(NavigationInput::Action action, const InputRouter& router) const;

    // The navigation actions that a node or a layer above this one held when the frame began, which the focus navigator leaves alone too.
    [[nodiscard]] const std::bitset<NavigationInput::kActionCount>& getWithheldActions() const noexcept {
        return withheld;
    }

    [[nodiscard]] int getOrder() const noexcept override {
        return kGuiOrder;
    }

    // Whether a point lies on what the GUIs drew in the last frame. A play area that leaves the pointers to the layers under it shows the world of the app, so a point on it lies on no GUI.
    [[nodiscard]] bool hitTest(math::Vec2 point) const override;

    // The points of the screen in one UI unit and what makes the gestures, which the UI sets at every frame.
    void configure(float pointsPerUnit, const Settings& value) noexcept;

    // The UI lists what it draws in a frame between these calls, from the bottom: each GUI with the clip it drew in and whether it took no input, and each region with its area and the pane it drew in. The layer hit tests them until the next frame. The end lets go of the pointers, keys and actions whose nodes stopped drawing in the frame.
    void beginShowing() noexcept;
    void show(const std::shared_ptr<Gui>& gui, const std::optional<math::Rect2D>& clip, bool inert);
    void showRegion(const std::shared_ptr<PointerRegion>& region, const math::Rect2D& area, std::optional<Panes::Id> pane);

    // Lists a region that takes only the drag of a finger, before what lies under it, and leaves every other press, the hover and the wheel to that, such as the edge of a screen that a finger drags back. It leaves the fingers on a play area to the game too, unless it lies `overPlay`.
    void showEdge(const std::shared_ptr<PointerRegion>& region, const math::Rect2D& area, std::optional<Panes::Id> pane, bool overPlay);
    void endShowing(std::uint64_t frame);

    // Gives the pointers held still long enough to their long presses, at the real time of the UI in seconds.
    void advance(double seconds);

    [[nodiscard]] std::span<const Decision> getDecisions() const noexcept {
        return decisions;
    }

    // Whether a press of a node or a region holds a pointer, such as a button that a finger holds down or a slider that the mouse drags.
    [[nodiscard]] bool isPressing() const noexcept;

    // Finds what the pointer of the frame lies over, at a point in UI units or nowhere, in what the GUIs drew in the last frame, which the nodes read while they draw the frame. A finger lies over what it touches only until it lifts.
    void trackPointer(const std::optional<math::Vec2>& position, bool touch);

    // Lets go of every pointer and forgets the GUIs, such as when the UI stops.
    void reset() noexcept;

    [[nodiscard]] Focused findFocused() const;

    // The innermost node under a point in UI units that listens to `filesDrop` and is enabled, in what the GUIs drew in the last frame. What lies over it, such as a dialog, takes the point as it takes the pointer.
    [[nodiscard]] FileTarget findFileTarget(math::Vec2 point) const;

    // The keys that a node holds or that it took since the last frame, which the navigation of the UI and the game read as up meanwhile, so a key that went down and up between two frames stays with its node too.
    [[nodiscard]] std::bitset<input::Controls::kKeyCount> getHeldKeys() const noexcept {
        return heldKeys | takenKeys;
    }

    bool handlePointer(const PointerEvent& event) override;
    bool handleKey(const KeyEvent& event) override;
    bool handleText(const TextEvent& event) override;
    bool handleAction(const ActionEvent& event) override;
    [[nodiscard]] bool isUsingPointer(bool held) const override;
    [[nodiscard]] bool isUsingPress(const PointerEvent& down) const override;
    [[nodiscard]] bool isUsingKeyboard(bool held) const override;
    [[nodiscard]] bool isAnimating() const override;

  private:
    // A node of a GUI or a region that hears a pointer, with the part of the node under the pointer where the hit test found it, whether that part claims the pointer and whether the node was enabled.
    struct Target {
        std::weak_ptr<Gui> gui{};
        std::weak_ptr<PointerRegion> region{};
        NodeHandle node{};
        std::uint32_t part = 0;
        bool claims = false;
        bool enabled = true;

        [[nodiscard]] bool isEmpty() const noexcept {
            return node.isNull() && region.expired();
        }
        [[nodiscard]] bool isSame(const Target& other) const noexcept;
    };

    // A pointer that went down on the layer: the targets of the members of its arena with the place of the innermost pinch among them, the target that claimed it or that it slid onto, whether that target takes sliding pointers, the target that its press went down on, whether the press stays the app's, whether the layer took the press, whether the pointer belongs to the targets alone, and where it went down and is now, whether it travelled past the slop, whether the holder heard that it rests, whether a node won it for a swipe and which member won it for its scroll. The pointer frame of the UI hears every other pointer.
    struct Press {
        bool active = false;
        PointerEvent::Device device = PointerEvent::Device::Mouse;
        std::uint64_t id = 0;
        input::MouseButton button = input::MouseButton::Left;
        std::weak_ptr<Gui> gui{};
        std::array<Target, GestureArena::kMaxMembers> members{};
        std::size_t memberCount = 0;
        std::optional<std::size_t> pinchMember{};
        Target holder{};
        bool slides = false;
        Target pressed{};
        bool appPress = false;
        bool taken = false;
        bool native = false;
        bool precise = false;
        int clicks = 0;
        math::Vec2 start;
        math::Vec2 position;
        double started = 0.0;
        double time = 0.0;
        bool travelled = false;
        bool rested = false;
        bool swiping = false;
        std::optional<std::size_t> scrolled{};

        // Whether another button of the pointer went down or up while a node holds the press of its first button.
        [[nodiscard]] bool isJoinedBy(const PointerEvent& event) const noexcept {
            return active && button != event.button && (!holder.isEmpty() || !pressed.isEmpty());
        }
    };

    // A pointer that hovers, with the targets it is over from the innermost out.
    struct Hover {
        bool active = false;
        PointerEvent::Device device = PointerEvent::Device::Mouse;
        std::uint64_t id = 0;
        std::array<Target, Gui::kMaxDepth> path{};
        std::size_t depth = 0;
        bool taken = false;
        PointerEvent last{};
    };

    // A GUI or a region as it was shown, from the bottom.
    struct Shown {
        std::weak_ptr<Gui> gui{};
        std::weak_ptr<PointerRegion> region{};
        std::optional<math::Rect2D> clip{};
        math::Rect2D area{};
        std::optional<Panes::Id> pane{};
        bool inert = false;

        // Whether the region is an edge, and whether it takes the fingers on a play area too.
        bool edge = false;
        bool overPlay = false;
    };

    static constexpr std::size_t kMaxHovers = 4;

    // How long the pointer lies over the same targets, in seconds, before content that came to lie under it at rest is hovered, so the rows of a list that scrolls fast do not flash.
    static constexpr double kHoverRest = 0.1;

    // The node with the focus, or no node while a control edits.
    [[nodiscard]] Focused findListening() const;

    // Hands a key or a text to the node with the focus, and to the text session and the keys of the UI after it.
    bool hearKey(const KeyEvent& event);
    bool hearText(const TextEvent& event);

    // What the person types after a key or an action that leaves the field being edited waits for the frame that answers it, so it reaches what has the focus then. The input goes on in its order, up to the next one that leaves a field.
    void leaveField() noexcept;
    [[nodiscard]] bool isLeavingField() const noexcept {
        return leaving && framesSinceLeaving == 0;
    }
    void handTypedAhead();
    [[nodiscard]] static bool hearText(const Focused& focused, const TextEvent& event);

    // Hands a key or an action to the node that holds it, or a press of one to the node with the focus and out from it until a node takes it, which then holds it, and returns whether a node had it.
    bool route(Target& holder, bool press, bool release, core::FunctionRef<bool(Component&, InputContext&)> take);

    // The pane that the pointer lies over at a point, or none where an open overlay keeps the point from the panes under it.
    [[nodiscard]] std::optional<Panes::Id> findReachedPane(math::Vec2 point) const;

    // Fills the targets under a point, from the innermost out, and returns how many there are: the nodes of the topmost GUI that takes the point in the pane under it, or the topmost region there. A node appears once, with the part the point lies on.
    std::size_t findPath(math::Vec2 point, std::span<Target> found, bool finger) const;

    // Writes the nodes of a GUI from an entry of its display list out, and returns how many there are.
    [[nodiscard]] static std::size_t writePath(const std::shared_ptr<Gui>& gui, std::size_t entry, std::span<Target> found);

    // Whether a node of a GUI takes a press as its own, as a control does and an area that scrolls or a play area does not.
    [[nodiscard]] bool takesPresses(const std::shared_ptr<Gui>& gui, const DisplayList::Entry& entry) const;

    // Whether a point lies on a pane that draws right over the pane of an open overlay, such as the edit menu of a field in a popup.
    [[nodiscard]] bool isOverOverlay(math::Vec2 point) const;

    [[nodiscard]] Press* findPress(PointerEvent::Device device, std::uint64_t id) noexcept;

    // Whether a target drew in a frame: a node that drew in it, or a region that the UI showed in it.
    [[nodiscard]] bool isShown(const Target& target, std::uint64_t frame) const;
    [[nodiscard]] Hover* findHover(PointerEvent::Device device, std::uint64_t id) noexcept;

    // Returns the part of a target under a point, or 0 when the point lies on the target as a whole or off it.
    [[nodiscard]] std::uint32_t findPart(const Target& target, math::Vec2 point, bool finger);

    // Returns the innermost node under a point that takes sliding pointers, or an empty target.
    [[nodiscard]] Target findSlideTarget(const PointerEvent& event);

    // Returns what a target wants from a pointer that goes down on it, which a part asks as a press.
    [[nodiscard]] GestureInterest getInterest(const Target& target, const PointerEvent& down) const;

    bool press(const PointerEvent& event);
    bool holdFocused(Press& record, const PointerEvent& event);
    bool startPinch(Press& record, const PointerEvent& down, std::size_t count);
    bool move(const PointerEvent& event);
    bool end(const PointerEvent& event);
    bool wheel(const PointerEvent& event);

    // Hands an event that no node holds to the pointer frame of the UI and leaves it to the layers under this one.
    bool passOn(const PointerEvent& event);

    // Hands an event of a pointer that no target holds alone to the pointer frame of the UI.
    void forward(const Press& record, const PointerEvent& event);

    // Returns the event with the precision of the pen that its press took when it went down.
    [[nodiscard]] static PointerEvent withPrecision(const PointerEvent& event, const Press& record);

    // Whether a press is the UI's, and whether a target is a play area, whose presses stay the app's.
    [[nodiscard]] bool isUsingPress(const Press& record) const;
    [[nodiscard]] bool isPlayArea(const Target& target) const;

    // Whether the layer keeps a pointer from the layers under it, from the targets that lie under it, the innermost first.
    [[nodiscard]] bool keepsPointer(std::span<const Target> targets) const;

    // Whether the node of a target hears the hover and the wheel over it.
    [[nodiscard]] bool takesHoverAndWheel(const Target& target) const;

    // Moves a pointer that slides onto or off a node that takes sliding pointers.
    void slide(Press& record, const PointerEvent& event);

    // Hands an event to a target with the part of it under the pointer, and returns false once the target lets the pointer go or is gone.
    bool deliver(const Target& target, const PointerEvent& event, std::uint32_t part = 0);

    // Counts a press that goes down among the quick presses of its button and its kind of device.
    [[nodiscard]] int countPress(const PointerEvent& down);

    // Whether a control that claimed the pointer at once, such as a slider, waits to hear that the pointer rested for the time of a long press, which it hears beside what it does with the pointer, and tells it once the pointer did.
    [[nodiscard]] bool awaitsRest(const Press& record) const;
    void tellRests();

    // Whether the node of a target listens to long presses.
    [[nodiscard]] static bool hearsLongPress(const Target& target);

    // Whether a gesture takes a press away from the node that it started on, as the scroll of an area, the pan of a surface and a pinch do.
    [[nodiscard]] static bool takesPress(GestureArena::Gesture gesture) noexcept;

    // Tells the node that won the pointer for a swipe that the pointer let go far and quickly enough for one.
    void endSwipe(const Press& record, const PointerEvent& lifted);

    // Tells a target that the pointer of its press rested for the time of a long press.
    void rest(const Target& target);

    // Tells a target that it won the arena of the pointer of its press with a gesture, and the innermost target that the mouse or a pen hovers which of its parts it is over.
    void win(const Target& target, GestureArena::Gesture gesture, math::Vec2 origin);

    // Where the travel of a drag counts from as a pointer that travelled past the slop starts it.
    [[nodiscard]] math::Vec2 findDragOrigin(const Press& record) const noexcept;
    void setHoveredPart(const Target& target, std::uint32_t part);
    void setOver(const Target& target, bool over);

    // Tells the nodes that a hovering pointer left and entered that it did, from the common ancestor of the targets it was over and the targets of the path that the layer found under it last.
    void hover(const PointerEvent& event, std::size_t depth, bool taken);
    void leaveHover(Hover& record, const PointerEvent& event);

    // Returns how many outer targets the targets that a pointer hovers share with others, the innermost first in both.
    [[nodiscard]] static std::size_t countShared(const Hover& record, std::span<const Target> under) noexcept;

    // Looks again at what lies under the mouse or a pen at rest, whose content scrolled, laid out again or changed: what left it is no longer hovered, and what came to lie there is hovered once it rests, unless the person went on with the keys or a gamepad meanwhile.
    void hoverAgain(const std::optional<math::Vec2>& position);

    // Whether the layer already waits for the same targets to rest under the pointer.
    [[nodiscard]] bool isAwaited(std::span<const Target> under) const noexcept;

    // Adds the gestures that a target wants to the members of an arena from a count of members, and returns the new count.
    std::size_t addMembers(const GestureInterest& interest, const Target& target, std::size_t count);

    // Adds what the edges over the path of a finger that went down want, before the members of the path, and returns their count.
    std::size_t addEdges(const PointerEvent& down, std::size_t depth);

    // Ends the press of a pointer that the arena gave to another member, and hands the press to a member that won it as a press of its own, such as a long press.
    void follow(Press& record, const GestureArena::Decision& made);

    // Follows and keeps the decisions the arena made since the last call, with the node of the member that won each one.
    void collectDecisions(double time);

    Backend& backend;
    FocusNavigator& focus;
    ActionAnswer actionAnswer;
    const Layer* front = nullptr;
    std::bitset<NavigationInput::kActionCount> withheld;
    GestureArena arena;
    std::vector<Shown> shown;
    std::array<Press, GestureArena::kMaxPointers> presses{};
    std::array<Hover, kMaxHovers> hovers{};

    // The area that the finger which lifted last scrolled.
    Target flung;
    std::array<std::array<input::PressCounter, PointerFrame::kButtonCount>, core::EnumNames<PointerEvent::Device>::kNames.size()> counters{};
    Settings settings;
    std::vector<Decision> decisions;
    std::array<GestureArena::Member, GestureArena::kMaxMembers> members{};
    std::array<Target, GestureArena::kMaxMembers> memberTargets{};
    std::array<Target, Gui::kMaxDepth> path{};
    std::array<Target, Gui::kMaxDepth> tracked{};
    std::size_t trackedCount = 0;
    std::array<Target, Gui::kMaxDepth> awaited{};
    std::size_t awaitedCount = 0;
    double awaitedSince = 0.0;
    double clock = 0.0;
    bool pointing = false;
    bool trackedTouch = false;
    bool playAreasOpen = false;
    std::array<Target, input::Controls::kKeyCount> keyHolders{};
    std::array<Target, NavigationInput::kActionCount> actionHolders{};
    std::bitset<input::Controls::kKeyCount> heldKeys;
    std::bitset<input::Controls::kKeyCount> takenKeys;

    // What the person typed after a key or an action that leaves the field, whether it still waits, and how many frames began since the UI read that key or action.
    std::vector<std::variant<KeyEvent, TextEvent>> typedAhead;
    bool leaving = false;
    int framesSinceLeaving = 0;
};

} // namespace haylen::ui
