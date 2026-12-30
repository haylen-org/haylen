#pragma once

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/input/InputDevice.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/FocusDirection.hpp"
#include "haylen/ui/FocusWrap.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/NavigationInput.hpp"
#include "haylen/ui/NodeHandle.hpp"
#include "haylen/ui/OverlayCollector.hpp"
#include "haylen/ui/TargetId.hpp"
#include "haylen/ui/paint/Panes.hpp"

namespace haylen::ui {

class KeyState;

class Component;
class DragSession;
class Gui;
class NavigationInput;
class PointerFrame;

// Moves the keyboard, gamepad and remote focus between the controls of mounted GUIs. Controls register as targets while they draw, and at the start of the next frame the navigation actions move the focus among them, press the focused control or go back, following explicit neighbors, focus scopes and wrap options. The focus stays inside the GUI that holds it, inside the focus scope that traps it, such as a dialog, and inside the overlay on top, such as a menu, and a GUI that stops drawing, such as the GUI of a covered scene, gets its focus back once it draws again. A play area is a target that stands for the game: while it holds the focus the directions, accept and menu belong to the app, and Tab or `uiFocus` move the focus to the controls of its GUI and back.
class FocusNavigator final {
  public:
    // What a node hears of the focus: that it came, that it left, or that the player cancelled inside the focus scope or GUI of the node.
    enum class Notice : std::uint8_t {
        Focus,
        Blur,
        Cancel,
    };

    // What holds the focus: nothing, a control of a GUI, or a play area, which gives the navigation input to the game.
    enum class Owner : std::uint8_t {
        None,
        Control,
        PlayArea,
    };

    // A move the innermost collection around the focus answers itself: a page back or forward, its first or last item, or a wrap past one of its ends along its axis in the direction the player pressed.
    struct Paging {
        enum class Kind : std::uint8_t {
            Previous,
            Next,
            First,
            Last,
            Wrap,
        };

        Kind kind = Kind::Next;
        FocusDirection direction = FocusDirection::Down;
    };

    static constexpr std::size_t kHistoryLimit = 32;

    FocusNavigator(DragSession& dragSession, const Panes& framePanes, const ItemStack& itemStack) : drag(dragSession), panes(framePanes), items(itemStack) {}

    // Reads the navigation actions and the keys of the frame and moves, presses or cancels among the targets of the last frame, leaving alone the actions that `withheld` marks, which a node or a layer above took. It runs after the backend starts the frame and before GUIs draw.
    void update(const NavigationInput& navigation, const KeyState& keys, const std::bitset<NavigationInput::kActionCount>& withheld, input::InputDevice lastDevice, bool hasPointerDevice, const PointerFrame& pointer);

    void beginDraw();
    void beginGui(const Gui& gui);
    void enter(const Component& component, TargetId node, const math::Rect2D& bounds);
    void leave();

    // Registers an item of the component being drawn as a place the focus can go, unless it or a node around it cannot take the focus or it is disabled. A target outside the clip of its pane did not show, so a direction or accept while it has the focus brings it into view first.
    void addTarget(TargetId item, const math::Rect2D& bounds);

    // Registers a text field as `addTarget` does, which starts editing when tab reaches it.
    void addTextTarget(TargetId item, const math::Rect2D& bounds);
    void addPlayArea(TargetId item, const math::Rect2D& bounds);
    void endDraw();

    // The overlays that float over the GUIs, which keep the focus inside the one on top and close with cancel.
    [[nodiscard]] OverlayCollector& getOverlays() noexcept {
        return overlays;
    }
    [[nodiscard]] const OverlayCollector& getOverlays() const noexcept {
        return overlays;
    }

    // Names the targets registered between these calls after an open overlay, which the focus moves among apart from the GUIs under it.
    void beginOverlay(TargetId key);
    void endOverlay();
    [[nodiscard]] bool isDrawingOverlay() const noexcept {
        return !drawingOverlays.empty();
    }

    // Makes the component being drawn a collection that scrolls itself: its targets form a scope that answers paging and the wraps along its axis, and a move that enters it from outside lands on `preferred` when that target is registered.
    void beginCollection(const math::Rect2D& bounds, bool horizontal, TargetId preferred);

    // Takes the paging the player asked of the collection being drawn this frame.
    [[nodiscard]] std::optional<Paging> takePaging();

    // The target to bring into view this frame, because the focus moved to it or the player asked to see it again.
    [[nodiscard]] TargetId getReveal() const noexcept {
        return reveal;
    }

    // Names the targets the components of a cell register after the collection that owns the cell, with the item it shows and the part they belong to.
    void enterCell(const Component& collection, std::string_view item);
    void leaveCell() noexcept;

    // Registers the focused target of an item whose cell does not draw, at the place the item would take, so the focus stays on the item.
    void addProxyTarget(TargetId item, const math::Rect2D& bounds);

    [[nodiscard]] std::size_t getTargetCount() const noexcept {
        return building.targets.size();
    }
    [[nodiscard]] TargetId getTargetId(std::size_t index) const noexcept {
        return building.targets[index].id;
    }

    // Gives a target of the last frame the focus as a screen reader asks, after `update` and before the GUIs draw, and returns whether the target is there. The keys and the actions reach its node from here on.
    bool focusTarget(TargetId item);

    // Act on the target that `focusTarget` gave the focus: press it as accept does, or hand it a direction it uses itself, such as right to raise a slider. A target that went meanwhile takes nothing.
    void pressTarget(TargetId item);
    void stepTarget(TargetId item, FocusDirection direction);

    // Moves the focus in the next frame as Tab does from a target of the last frame, forward or backward as Shift and Tab do, or as the Tab key does when the target is not there or for no target, such as for a native view whose own controls the focus of the keyboard left past their last or their first one and for the tab key of a native text field.
    void tabFrom(TargetId item, bool backward);

    // Whether Shift and Tab moved the focus onto the target, which still holds it, so a native view takes the focus at its last control.
    [[nodiscard]] bool isTabbedBackward(TargetId item) const noexcept {
        return item != 0 && focusId == item && tabbedBackward == item;
    }

    // Returns the offset that brings the target to show into view in an area that scrolls along an axis and drew the targets from `first` on, out of `maximum` from the offset `current`, as little as it moves, or nothing when the area drew no such target. The target keeps the `room` free on both sides, such as the length of the fade of the edges, unless the content ends there or the view is too short for both. The area moves the target by the change at once, so the areas around it, which draw after it, scroll it into view where it will show, from the innermost out in one frame.
    [[nodiscard]] std::optional<double> revealIn(std::size_t first, const math::Rect2D& view, bool horizontal, double current, double maximum, double room);

    // Returns the focused target among the targets registered since `first`, or nothing.
    [[nodiscard]] std::optional<TargetId> findFocusedSince(std::size_t first) const;
    [[nodiscard]] bool hasTargetSince(std::size_t first, TargetId item) const;

    // Gives the focus to the first target registered since `first` and returns whether there is one.
    bool focusFirstSince(std::size_t first);

    // Counts the targets registered since `first` as shown, such as those of an item a collection scrolls into view, so a direction moves on from them before they arrive.
    void markShownSince(std::size_t first) noexcept;

    // Keeps the controls drawn meanwhile out of navigation, such as those of a carousel page sliding out.
    void suspendTargets(bool value) noexcept {
        suspended = value;
    }
    [[nodiscard]] bool areTargetsSuspended() const noexcept {
        return suspended;
    }

    // Gives the focus to an item of the pane being drawn, as a script or a component asks. The ring shows when the player already navigates, last used a gamepad or has no pointer device.
    void focus(TargetId item, const math::Rect2D& bounds);

    // Gives the focus to an item of the pane being drawn that a pointer pressed, the way a click focuses an item: its pane comes to the front, nothing scrolls into view, and the ring stays hidden until the player navigates.
    void focusPressed(TargetId item, const math::Rect2D& bounds);
    void clear();

    // Drops the control a GUI keeps for when it draws again, once the GUI is unmounted, and lets go of the GUI in the frames drawn so far, which may outlive it.
    void forget(const Gui& gui);

    // Keeps the focused control for its GUI, which gives it the focus back once it draws its controls again while the focus is on no control, such as the GUIs under a presentation that opens and takes the focus.
    void parkFocus();

    // Gives the first control of a GUI that comes, such as the GUI of a screen that appears, to a player who navigates, once its controls draw while nothing has the focus. A control with autofocus takes the focus from it until the player moves on.
    void seekFocus(const Gui& gui) noexcept;

    // Tells in every frame that a component chose the item that takes the focus next and still waits for it, such as a collection whose focused item went away, so a focus lost in the frame goes to no other control.
    void awaitFocus() noexcept {
        awaited = true;
    }

    // Whether the component being drawn and every node around it can take the focus.
    [[nodiscard]] bool isFocusable() const noexcept;

    // Whether the focus is on a control of the GUI and pane being drawn, which autofocus leaves alone.
    [[nodiscard]] bool hasFocusHere() const;

    // Returns where the focused control of the pane being drawn lies when it lies inside the area, such as the child of a context menu.
    [[nodiscard]] std::optional<math::Rect2D> findFocusIn(const math::Rect2D& area) const;

    [[nodiscard]] bool isRingVisible() const noexcept {
        return ringVisible;
    }
    [[nodiscard]] bool isRingShown(TargetId item) const;

    // Whether the player pressed `uiCancel` this frame for a pane that closes with it, such as a closable window: the pane with the focus while no overlay is open, since cancel closes the overlay on top first. The pane being asked answers cancel, so the app actions leave the next press to it.
    [[nodiscard]] bool answerCancel(std::optional<Panes::Id> pane);

    // The pane that holds the focus, which a floating window comes to the front for.
    [[nodiscard]] std::optional<Panes::Id> getFocusedPane() const noexcept {
        return focusedItem != 0 ? focusedPane : std::nullopt;
    }

    // Takes a cancel that no focus scope answers before the root of the GUI hears it, while the handler returns true, such as the system back that the navigation of the app answers.
    void setBackHandler(std::function<bool()> handler) {
        backHandler = std::move(handler);
    }

    // Finds the GUI that the app mounted for a GUI of a screen, the one that shows it in a region, or the GUI itself, whose root hears a cancel that nothing else answers, so a screen inside a frame never keeps the person from leaving the frame.
    void setFrameFinder(std::function<const Gui*(const Gui&)> finder) {
        frameFinder = std::move(finder);
    }

    // Whether the UI answers `uiCancel`, `uiAccept` and `uiFocus` itself in the next frame: cancel while a control or a play area has the focus, a control is being edited, a popup is open, an item is carried or the focused window closes with it, accept while a control has the focus, and `uiFocus` while a GUI has the focus or draws a play area.
    [[nodiscard]] bool answersCancel() const noexcept {
        return cancelAnswered;
    }
    [[nodiscard]] bool answersAccept() const noexcept {
        return acceptAnswered;
    }
    [[nodiscard]] bool answersFocus() const noexcept {
        return focusAnswered;
    }

    // Whether nothing has the focus and a direction takes it back into a GUI that had it before.
    [[nodiscard]] bool answersDirections() const noexcept {
        return returnAnswered;
    }

    [[nodiscard]] Owner getOwner() const noexcept;

    // Whether an item was being edited when the frame ended, such as a text field or a dragged slider.
    [[nodiscard]] bool isEditing() const noexcept {
        return editing;
    }

    // Whether the player pressed `uiMenu` this frame, which opens the context menu around the focus.
    [[nodiscard]] bool isMenuPressed() const noexcept {
        return menuPressed;
    }

    // How long accept is held on a control for a long press, in seconds, which the theme gives.
    void setLongPressDuration(float seconds) noexcept {
        longPressDuration = seconds;
    }

    // The bounds of the control whose long press the node hears in this frame, because accept was held on it, `uiMenu` was pressed where no context menu lies around the focus, or a screen reader asked for it, or nothing.
    [[nodiscard]] std::optional<math::Rect2D> findLongPress(TargetId node) const noexcept;

    // Whether a long press on the node being drawn does something: a node around it, or itself, listens to long presses, or a context menu lies around it.
    [[nodiscard]] bool offersLongPress() const noexcept;

    // Gives a target of the last frame a long press, as a screen reader does: to the innermost node around it that listens, or to the context menu around it.
    void longPressTarget(TargetId item);

    // An area that scrolls, once its content drew: the view that its content shows through, how many targets the frame held before that content and its axis. The content continues by `before` past the start of the view, its left or its top, and by `after` past its end, once a motion under way ends, which still moves the offset by `moving`, and `resting` tells whether nothing moves it.
    struct ScrollArea {
        TargetId id = 0;
        math::Rect2D view;
        std::size_t firstTarget = 0;
        bool horizontal = false;
        float before = 0.0F;
        float after = 0.0F;
        float moving = 0.0F;
        bool resting = true;
    };

    // Adds an area that the directions scroll while the next control lies farther than what it shows, or while no control is left that way and its content goes on, so the player reads what lies between the controls. The areas inside it add themselves before it.
    void addScrollArea(const ScrollArea& area);

    // Lets the one control that joined the frame after its first `first` targets count as `bounds` for the moves between controls, such as the control at the end of a labelled row, which a move down from a control at the start of the page otherwise passes by.
    void spanSince(std::size_t first, const math::Rect2D& bounds) noexcept;

    // Takes the step that a direction asked of an area in this frame, -1 toward the start of its content and 1 toward its end, on the screen.
    [[nodiscard]] std::optional<int> takeStep(TargetId area) noexcept;

    // Whether a target that the directions reach joined the frame after its first `first` targets.
    [[nodiscard]] bool hasNavigableSince(std::size_t first) const noexcept;

    // Moves the focus on from an item that ended its editing for a direction, in the next frame, such as a field of one line that a gamepad leaves.
    void moveFrom(TargetId item, FocusDirection direction) noexcept {
        pendingLeave = {item, direction};
    }

    // Takes the direction the focused component uses itself this frame, such as left and right on a slider.
    [[nodiscard]] std::optional<FocusDirection> takeDirection(TargetId node);

    // What the keyboard, a gamepad or a remote does to an item through the focus in a frame: whether accept pressed it and whether accept still holds it down.
    struct Activation {
        bool pressed = false;
        bool held = false;
    };

    // Takes the activation of an item of the pane being drawn, which accept presses while the item has the focus and holds until accept goes up, and gives the item the focus when it takes it. A disabled item takes nothing.
    [[nodiscard]] Activation takeActivation(TargetId item, bool takesFocus);

    // The target with the focus, which the navigator keeps itself, or 0, and whether accept pressed a target in this frame, for the items that answer accept without taking it, such as the rows of a list.
    [[nodiscard]] TargetId getFocusedTarget() const noexcept {
        return focusId;
    }
    [[nodiscard]] bool isActivated(TargetId item) const noexcept {
        return item != 0 && activatedId == item;
    }

    // Takes whether the player moved the focus to a node with the keyboard, a gamepad or a remote in the last frame, which the node answers with the sound of the focus while it draws.
    [[nodiscard]] bool takeArrival(TargetId node) noexcept;

    // Takes the first event waiting for a node, in the order they came, or nothing once none waits.
    [[nodiscard]] std::optional<Notice> takeNotice(TargetId node) noexcept;

    // The GUI and the node id that hold the focus, or nothing. The GUI is only compared, never read, since it may have been unmounted.
    [[nodiscard]] const Gui* getFocusedGui() const noexcept;
    [[nodiscard]] std::string_view getFocusedName() const noexcept;

    // A target of the last frame as the search of the focus sees it, for the tools: the node and the item and part of a collection cell it belongs to, its GUI, which is only compared, its bounds on the screen, and whether it holds the focus, is a play area, showed inside the clip of its pane and takes text.
    struct DrawnTarget {
        std::string_view node;
        std::string_view item;
        std::string_view part;
        const Gui* gui = nullptr;
        math::Rect2D bounds;
        bool focused = false;
        bool play = false;
        bool shown = false;
        bool inputable = false;
    };

    // Lists the targets of the last frame in the order they drew. The names stay valid until the next frame draws.
    void collectTargets(std::vector<DrawnTarget>& out) const;

    // The item and the part of a collection cell that hold the focus, empty outside cells.
    [[nodiscard]] std::string_view getFocusedItem() const noexcept;
    [[nodiscard]] std::string_view getFocusedPart() const noexcept;

    // The node that holds the focus in the GUI that `getFocusedGui` names, as the last frame drew it, which is the control inside the cell for the focus on a part of a cell of a collection and the collection for the focus on a whole cell, or the null handle.
    [[nodiscard]] NodeHandle getFocusedNode() const noexcept;

  private:
    // Who takes a long press inside a node: the innermost node that listens, with the overlay it draws in, unless a context menu lies closer, and whether a context menu lies around.
    struct LongPresses {
        TargetId listener = 0;
        TargetId overlay = 0;
        bool menu = false;
    };

    // Accept that is held on a control whose long press a node hears, so the control is pressed as accept goes up.
    struct AcceptHold {
        TargetId item = 0;
        bool heard = false;
    };

    // A node of the frame, whose `holds` tells whether accept on it waits for its release, because its long press has a listener.
    struct Node {
        TargetId id = 0;
        const Gui* gui = nullptr;
        NodeHandle handle;
        std::string name;
        std::string item;
        std::string part;
        std::array<std::string, 4> neighbors;
        std::uint8_t usedDirections = 0;
        std::optional<std::size_t> scope;
        LongPresses longPresses;
        bool holds = false;
    };

    struct Scope {
        TargetId id = 0;
        math::Rect2D bounds;
        bool trap = false;
        FocusWrap wrap = FocusWrap::None;
        std::optional<std::size_t> parent;
        bool collection = false;
        bool horizontal = false;
        TargetId preferred = 0;
    };

    struct Target {
        TargetId id = 0;
        std::optional<Panes::Id> pane;
        math::Rect2D bounds;

        // Where the moves between controls find it, which is its bounds or the row that it stands for.
        math::Rect2D place;
        std::size_t node = 0;
        bool inputable = false;
        bool play = false;
        bool shown = true;
        bool navigable = true;
        TargetId overlay = 0;
    };

    // The control of a GUI that had the focus last and where it was.
    struct Holder {
        const Gui* gui = nullptr;
        TargetId item = 0;
        math::Rect2D bounds;
    };

    // A control that was asked to take the focus while it takes none, with its GUI and where it is.
    struct Request {
        const Gui* gui = nullptr;
        TargetId item = 0;
        math::Rect2D bounds;
    };

    // An area that scrolls with the end of its targets, and the GUI, the focus scope and the overlay that it lies in.
    struct Area {
        ScrollArea place;
        std::size_t lastTarget = 0;
        const Gui* gui = nullptr;
        std::optional<std::size_t> scope;
        TargetId overlay = 0;

        [[nodiscard]] bool holds(std::size_t target) const noexcept {
            return target >= place.firstTarget && target < lastTarget;
        }
    };

    // The target that a move finds and where it lies for the search: at its own bounds, or at the view of the area that scrolled every control of it away.
    struct Found {
        const Target* target = nullptr;
        math::Rect2D bounds;
        bool hidden = false;
    };

    struct GuiEntry {
        const Gui* gui = nullptr;
        std::optional<Panes::Id> pane;
        TargetId root = 0;
    };

    // Everything one frame of drawing registered.
    // The nodes of a frame are the first `nodeCount` of its list, whose other slots keep their storage for later frames.
    struct Frame {
        std::vector<Node> nodes;
        std::size_t nodeCount = 0;
        std::vector<Scope> scopes;
        std::vector<Target> targets;
        std::vector<GuiEntry> guis;
        std::vector<Area> areas;
    };

    // A component being drawn, with the node and the scope its targets belong to.
    struct Level {
        const Component* component = nullptr;
        TargetId id = 0;
        bool focusable = true;
        bool navigable = true;
        bool ring = true;
        std::optional<std::size_t> node{};
        std::optional<std::size_t> scope{};
        LongPresses longPresses{};
    };

    // A control whose edge lies past the view by up to this share of it takes the focus and comes into view, and a rest of the content up to the other share scrolls in while the focus leaves the area.
    static constexpr float kReachShare = 0.5F;
    static constexpr float kRestShare = 0.125F;

    // Content that continues by less than this lies at its end.
    static constexpr float kSettleDistance = 0.5F;

    static constexpr std::array<std::pair<NavigationInput::Action, FocusDirection>, 4> kDirectionActions{{
        {NavigationInput::Action::Left, FocusDirection::Left},
        {NavigationInput::Action::Right, FocusDirection::Right},
        {NavigationInput::Action::Up, FocusDirection::Up},
        {NavigationInput::Action::Down, FocusDirection::Down},
    }};

    [[nodiscard]] bool isInClip(const math::Rect2D& bounds) const;
    [[nodiscard]] static std::uint8_t toBit(FocusDirection direction) noexcept;
    [[nodiscard]] static bool wrapsAlong(FocusWrap wrap, FocusDirection direction) noexcept;
    [[nodiscard]] static bool isSameSpace(const Gui* first, const Gui* second) noexcept;

    [[nodiscard]] const Target* find(const Frame& frame, TargetId item) const noexcept;
    [[nodiscard]] const Target* findNamed(const Gui* gui, std::string_view name) const noexcept;
    [[nodiscard]] std::optional<std::size_t> findTrap(std::optional<std::size_t> scope) const noexcept;
    [[nodiscard]] std::optional<std::size_t> findWrap(std::optional<std::size_t> scope, std::optional<std::size_t> trap, FocusDirection direction) const noexcept;
    [[nodiscard]] bool isInside(const Target& target, std::optional<std::size_t> scope) const noexcept;
    [[nodiscard]] bool isPeer(const Target& source, const Target& target) const noexcept;
    [[nodiscard]] std::optional<Found> search(const Target& source, const math::Rect2D& from, std::optional<std::size_t> scope, FocusDirection direction, const Area* area = nullptr) const;
    [[nodiscard]] std::optional<Found> searchAround(const Target& source, FocusDirection direction);
    [[nodiscard]] math::Rect2D getDeparture(const Target& source, const Area* within = nullptr) const noexcept;

    // Whether an area lies in the navigation space, the focus scope and the overlay of a target, and scrolls along a direction.
    [[nodiscard]] bool isAreaAlong(const Target& source, const Area& area, FocusDirection direction) const noexcept;

    // How far the near edge of a target or an area at `bounds` lies past the end of the view of an area that a direction points to, below zero for one in view.
    [[nodiscard]] static float getGap(const math::Rect2D& bounds, const ScrollArea& area, FocusDirection direction) noexcept;
    [[nodiscard]] static float getLength(const ScrollArea& area) noexcept;

    // Whether an area shows a target whole along its axis, or from its start when it is longer than the view.
    [[nodiscard]] static bool isInView(const Target& target, const ScrollArea& area) noexcept;

    // Whether the frame that ends drew the focused target out of the view of an area that changed its size and showed it in the frame before.
    [[nodiscard]] bool hasLostView() const noexcept;
    [[nodiscard]] static bool isSideways(FocusDirection direction) noexcept;
    [[nodiscard]] static bool isForward(FocusDirection direction) noexcept;

    // Moves the focus within the areas around it, or scrolls one of them, and returns whether that answered the direction.
    [[nodiscard]] bool moveInAreas(const Target& source, FocusDirection direction);

    // Scrolls the area that a direction enters while its next control lies farther than what it shows.
    [[nodiscard]] bool scrollToward(const Target& source, const Target& target, FocusDirection direction);

    // Finds the control nearest to the view of an area that a direction enters while every control of the area is scrolled out of that view.
    [[nodiscard]] const Target* findHidden(const Target& source, const Area& area, FocusDirection direction) const noexcept;
    [[nodiscard]] TargetId getTrapId(const Frame& frame, const Target& target) const noexcept;
    [[nodiscard]] bool hasTargets(const Gui* gui) const noexcept;
    [[nodiscard]] const Target* findPlayArea(const Target* source) const noexcept;
    [[nodiscard]] const Target* findControl(const Target& playArea) const noexcept;
    [[nodiscard]] std::optional<std::size_t> findCollection(std::optional<std::size_t> scope) const noexcept;
    [[nodiscard]] const Target& prefer(const Target& source, const Target& target) const noexcept;
    [[nodiscard]] bool takeRevealing(const Target& current, const KeyState& keys, bool accept);
    [[nodiscard]] bool takePageAction(const NavigationInput& navigation, const std::bitset<NavigationInput::kActionCount>& withheld, const Target& current);

    void addItem(TargetId item, const math::Rect2D& bounds, bool play, bool shown, bool inputable);
    [[nodiscard]] std::size_t addNode(const Level& level);
    void switchFocus(const Target* source);
    void move(const Target& source, FocusDirection direction, bool repeated = false);
    void tab(const Target& source, bool backward);
    void enter(bool backward);
    void apply(const Target& target);
    void activate(const Target& target);

    // Presses a control with accept: at once, or as accept goes up on a control whose long press a node hears, which shows it held from the start.
    void pressByAccept(const Target& target);

    // Follows accept that is held on a control: once it was held for a long press the listener hears it, and accept that goes up before presses the control.
    void followHold(const KeyState& keys);

    // Returns the node that hears a long press on a target, or 0.
    [[nodiscard]] TargetId findListener(const Target& target) const noexcept;
    void cancel(const Target* source);
    [[nodiscard]] TargetId findRoot(const Gui* gui) const noexcept;
    void arriveAt(TargetId item, const math::Rect2D& bounds);
    void returnFromRequest();
    void answerRequest();
    void remember(const Frame& frame, const Target& next, TargetId from);
    void keepControl(const Target& next, TargetId from);
    void restore();
    void park(const Gui& gui, TargetId item);
    void parkHistory();
    void focusNearest(const Gui* gui, const math::Rect2D& from);
    bool resumeFocus(const KeyState& keys);
    bool returnFocus(const KeyState& keys, bool accept);
    [[nodiscard]] const Holder* findReturn() const noexcept;
    void keepHolder();
    void unpark();
    void enterSought();
    void focusOverlay();
    void notify(TargetId node, Notice notice);

    // Keeps where a target of the last frame lies as where the focus is, or that nothing has it for null.
    void hold(const Target* focused);

    Frame drawn;
    Frame building;
    std::vector<Level> levels;
    const Gui* currentGui = nullptr;
    std::vector<TargetId> history;

    // The control that had the focus in each GUI that stopped drawing its controls, such as the GUI of a covered scene.
    std::vector<std::pair<const Gui*, TargetId>> parked;

    // The last control of each GUI that had the focus of a player who navigates, the GUI that had it last at the end.
    std::vector<Holder> holders;

    // The control that takes the focus once it can, until the focus goes elsewhere.
    std::optional<Request> requested;

    // Whether the app took the focus away and no control has it since, so the directions stay with the app.
    bool keptByApp = false;

    // Where the focus was when the GUI that held it left the GUIs that share the focus with it and nothing took the focus, so the next direction goes on from there.
    std::optional<math::Rect2D> lostPlace;

    // The GUI that came, whose first control `seekFocus` asks for, and that control once it took the focus and until the player acts on it.
    const Gui* sought = nullptr;
    TargetId given = 0;

    // Whether the app took the focus away in this frame, so nothing gives it back.
    bool cleared = false;

    // Whether a component waits in this frame for the item that takes the focus next.
    bool awaited = false;
    std::vector<std::pair<TargetId, Notice>> notices;
    std::optional<std::pair<TargetId, FocusDirection>> pendingDirection;

    // The node that used the direction of the last press itself, whose repeats never move the focus off it.
    std::optional<std::pair<TargetId, FocusDirection>> usedDirection;
    std::optional<std::pair<TargetId, Paging>> pendingPaging;

    // The area that a direction scrolls in this frame, and the focused target while the directions scroll away from it, or while it waits out of view, so they go on instead of bringing it back.
    std::optional<std::pair<TargetId, int>> pendingStep;
    TargetId readingFrom = 0;
    std::optional<std::pair<TargetId, FocusDirection>> pendingLeave;

    // The target that `tabFrom` moves on from in the next frame and whether it moves backward, and the target that Shift and Tab moved the focus onto.
    std::optional<std::pair<TargetId, bool>> pendingTab;
    TargetId tabbedBackward = 0;
    TargetId reveal = 0;

    // The target that the focus moved to once the GUIs drew, which the next frame brings into view.
    TargetId revealNext = 0;

    // The target that the last frame brought into view, which shows there from this frame on.
    TargetId revealedLast = 0;

    // How far the areas that scrolled the target to show in this frame moved it, which shows from the next frame on.
    math::Vec2 revealMoved;

    // Whether the navigation of the player moved the focus in this frame, and the node it moved to in the last one.
    bool navigated = false;
    TargetId arrival = 0;

    // The collection and the item of the cell being drawn, whose targets take their names.
    const Component* cellOwner = nullptr;
    std::string_view cellItem;

    // The drag and drop of the UI, whose carried payload cancel puts back instead of reaching a GUI.
    DragSession& drag;
    const Panes& panes;
    const ItemStack& items;
    std::vector<std::optional<Panes::Id>> cancelPanes;
    OverlayCollector overlays;
    std::vector<TargetId> drawingOverlays;

    // The target with the focus, the target that accept pressed in this frame and the one it holds until it goes up, and the item that was active when the last frame ended.
    TargetId focusId = 0;
    TargetId activatedId = 0;
    TargetId heldId = 0;
    std::optional<AcceptHold> acceptHold;
    std::optional<std::pair<TargetId, math::Rect2D>> longPress;
    float longPressDuration = 0.0F;
    TargetId editedAtEnd = 0;

    // The control that the focus left in this frame for a target that did not register yet.
    TargetId departed = 0;
    TargetId focusedItem = 0;
    TargetId returnControl = 0;
    TargetId focusedNode = 0;
    const Gui* focusedGui = nullptr;
    NodeHandle focusedHandle;
    std::string focusedName;
    std::string focusedCellItem;
    std::string focusedPart;
    std::optional<Panes::Id> focusedPane;
    math::Rect2D focusedBounds;
    TargetId activeAtEnd = 0;
    input::InputDevice lastInput = input::InputDevice::KeyboardMouse;
    bool pointerAvailable = true;
    bool pointerDown = false;
    bool ringVisible = false;
    bool cancelPressed = false;
    bool editing = false;
    bool focusedPlay = false;
    bool focusedShared = false;
    bool cancelAnswered = false;
    bool acceptAnswered = false;
    bool focusAnswered = false;
    bool returnAnswered = false;
    bool menuPressed = false;
    bool suspended = false;
    std::function<bool()> backHandler;
    std::function<const Gui*(const Gui&)> frameFinder;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<ui::FocusNavigator::Owner> : EnumTable<ui::FocusNavigator::Owner> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"control", Value::Control}, {"playArea", Value::PlayArea}}};
};

} // namespace haylen::core
