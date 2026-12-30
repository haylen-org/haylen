#pragma once

#include <optional>
#include <span>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/ScrollPhysics.hpp"
#include "haylen/ui/input/GestureArena.hpp"
#include "haylen/ui/input/PointerFrame.hpp"
#include "haylen/ui/input/VelocityTracker.hpp"

namespace haylen::ui {

// Decides which area a scroll gesture moves. A gesture of a wheel or a trackpad keeps the axis it starts along and goes to the innermost area under the pointer that can move along that axis the way it scrolls, or else to the innermost one that scrolls along it, and stays with that area, wherever the content goes, until the fingers leave a trackpad that reports the phases of its gestures, or until a device without phases pauses, turns to the other axis or rests while the pointer moves on. The momentum that the system adds to a trackpad once the fingers left keeps the gesture and reaches its area apart, which moves on by its own motion when it has one, and fingers that touch the trackpad reach every area under the pointer, which stops its motion. Every area that scrolls registers while it draws, in any order, and a gesture chooses among the areas of the frame before, so its first scroll already moves the area it chose. A gesture that starts as the pointer arrives over an area, before the area knows the pointer is there, chooses again in the next frame, which receives the first scroll too. A finger that drags past the slop goes to the innermost area it pressed whose axis the drag follows, from the frame after the areas it pressed offered themselves, even when that is the frame it lifts in, and stays with it until it lifts, unless it already drags an item. The areas around it that scroll along the same axis and that it pressed too form a chain with it, as nested scroll views do: the finger moves the innermost area while it has room, and what it travels past the end of an area moves the next one out, so only the outermost stretches past its end, and content stretched past an end comes back before an inner area moves the other way. A finger that lifts flings the innermost area of the chain that has room the way it moved, with the speed of the finger, and a fling that reaches the end of an inner area hands the speed it has left there to the next one out. A finger that lands on an area whose content glides catches the content and takes the area at once. A finger that the UI holds from its pointer, such as one that presses outside the field being edited, drags the areas the same way. An item that the pointer or a finger drags scrolls the innermost area under it that it nears the edge of and that can move that way, faster the closer it gets to the edge.
class ScrollArbiter final {
  public:
    // Steps of a wheel, points of the screen that a trackpad moved and points of the momentum that the system adds to a trackpad once its fingers left, with positive values for scrolling up and to the left.
    struct Wheel {
        math::Vec2 lines{};
        math::Vec2 points{};
        math::Vec2 momentum{};
    };

    // The part of a wheel that moves one area along its axis, with positive values toward its top or left end, how fast the fingers of a trackpad with phases move it in points per second from the times of their samples, and those fingers: whether they hold the gesture of the area, whether they touched the trackpad over the area and whether they left it, with the seconds since then as `Fling::late` counts them.
    struct AxisWheel {
        float lines = 0.0F;
        float points = 0.0F;
        float momentum = 0.0F;
        float velocity = 0.0F;
        bool held = false;
        bool touched = false;
        bool lifted = false;
        float late = 0.0F;
    };

    // The press that the areas follow, in UI units: where it started, how far it travelled since then and in this frame, how fast it moves in UI units per second from the times of its samples, as `VelocityTracker::getVelocity` and `VelocityTracker::getSettledVelocity` measure it, whether it started in this frame, whether it is down, whether it lifted in this frame, when it keeps the travel and the motion of its last frame and its speeds as it lifted, how many seconds before the frame it lifted, which are the time of the frame for a press without times, and whether a finger makes it. The settled speed is known only as the press lifts, since only a fling takes it. A press that the system cancelled or that the lost focus ended is no longer down and never lifted.
    struct Press {
        math::Vec2 start;
        math::Vec2 travel;
        math::Vec2 motion;
        math::Vec2 velocity;
        math::Vec2 settledVelocity{};
        float sinceLift = 0.0F;
        bool began = false;
        bool down = false;
        bool lifted = false;
        bool touch = false;
    };

    // How far a finger can travel along the axis of an area, in UI units, before the content of the area reaches an end: `forward` toward the bottom or right of the screen and `backward` toward the top or left, each negative when the content already lies past that end, as stretched content does. An area that `pulls` takes what a finger that moves forward travels once no area of its chain has room, as a list that pulls to refresh does.
    struct DragRoom {
        double forward = 0.0;
        double backward = 0.0;
        bool pulls = false;

        // The room of content that lies `start` past its start, in UI units of the linear pull of a finger, out of `maximum`, for content that moves the way the finger moves when `mirrored`, as the content of an area laid out right to left does, and against it otherwise.
        [[nodiscard]] static DragRoom along(double start, double maximum, bool mirrored, bool pulls) noexcept;

        [[nodiscard]] bool isPastEnd() const noexcept {
            return forward < 0.0 || backward < 0.0;
        }
    };

    // The part of the travel of the finger that moves one area of the chain in this frame, along its axis in UI units, and whether an area farther out takes what the finger travels past its ends, so its fling hands on its speed there.
    struct DragShare {
        double distance = 0.0;
        bool chained = false;
    };

    // The speed that a fling starts with, along the axis in UI units per second of the finger, and the seconds that it already flew before the time of the frame. They are below zero for a finger that lifted within the time of the frame, which moves the fling only by the part after the lift.
    struct Fling {
        double velocity = 0.0;
        float late = 0.0F;
    };

    // How fast an area scrolls, in UI units per second, while the player drags an item at its very edge.
    static constexpr float kEdgeSpeed = 1600.0F;

    // Adds a scroll of a wheel or a trackpad that the system took at `seconds` of `platform::InputClock`.
    void addWheel(math::Vec2 scroll, bool precise, platform::Event::ScrollPhase phase, double seconds) noexcept;

    // Adds the steps that the crown or the bezel of a watch turned, positive clockwise, which scroll as steps of a wheel that move the content forward while they turn clockwise. Its gesture goes to the innermost vertical area at the center of the window that can move that way, since a watch has no pointer.
    void addRotary(float steps) noexcept;

    // Starts a frame at `now` of `platform::InputClock`, in seconds, once the pointer frame of the UI has read the inputs of the frame, and settles the gestures from the areas of the frame before.
    void beginFrame(float seconds, double now, const PointerFrame& frame);

    // The wheel of the frame as it reached the UI, which node events report.
    [[nodiscard]] const Wheel& getWheel() const noexcept {
        return wheel;
    }

    // Returns the wheel of the frame for an area that scrolls along one axis, and nothing while the gesture belongs to another area. The `position` is how far the area shows from its top or left end, out of `maximum`, `hovered` says whether the pointer is over the area and nothing covers it, and `centered` whether the center of the window is.
    [[nodiscard]] AxisWheel takeWheel(ItemStack::Id area, const math::Rect2D& bounds, bool horizontal, double position, double maximum, bool hovered, bool centered);

    // Returns whether the drag of the finger belongs to an area that can scroll along `horizontal`, as the innermost area or as an area of its chain. An area that tells its `room` joins the chain of the areas around it, and one without it follows the finger alone with `getDragTravel`. An area whose node `won` the finger in the arena of the GUI layer takes a finger that landed and travelled past the slop before this one frame showed it at once.
    [[nodiscard]] bool takeDrag(ItemStack::Id area, const math::Rect2D& bounds, bool horizontal, std::optional<DragRoom> room, bool won = false);

    // Offers a surface around the areas, such as a sheet that its content pulls, to the drag that one of them takes along `horizontal`, and returns whether the surface is in its chain, always as the last one. A surface takes no drag on its own. Its `room` counts from the place where it rests highest, so a finger that moves up raises the surface before its content scrolls, and a finger that moves down lowers it once every area shows its start. What is left past the end of the content stretches the areas alone, and no fling passes from them to the surface.
    [[nodiscard]] bool joinDrag(ItemStack::Id surface, const math::Rect2D& bounds, bool horizontal, DragRoom room);

    // Returns the share of the travel of the finger that an area of the chain moves by in this frame, from its `room` before it moves, which every area of the chain tells in every frame while the finger is down.
    [[nodiscard]] DragShare takeDragShare(ItemStack::Id area, DragRoom room);

    // The fling of an area of the chain as the finger lifts, whose speed is zero for every area but one. `ScrollPhysics::Bounce` takes the settled speed, as the scroll views that it moves like do, and every other physics the speed at which the finger left the screen. A fling counts from the moment of the lift, so slow frames never delay it.
    [[nodiscard]] Fling takeRelease(ItemStack::Id area, ScrollPhysics physics) const noexcept;

    // Hands the speed that the fling of an area of the chain has left at its end to the next area out, which takes it with `takeFling` in the next frame.
    void handFling(ItemStack::Id area, Fling fling) noexcept;
    [[nodiscard]] std::optional<Fling> takeFling(ItemStack::Id area) noexcept;

    // Gives the drag of the press to an area that it landed on while the content of the area glided, from where the finger is. The areas around it along `horizontal` join its chain from the next frames on.
    void catchDrag(ItemStack::Id area, const math::Rect2D& bounds, bool horizontal, DragRoom room);

    // How far the finger is along an axis from where its drag counts, which is the slop past the place where it pressed, toward where it went as an area took it, or the place where it caught gliding content. The content of the area that takes the drag moves by it at once.
    [[nodiscard]] float getDragTravel(bool horizontal) const noexcept;

    // The points of the screen in one UI unit, which turn the slop, in points, into the UI units that a finger travels before its drag scrolls instead of pressing.
    void setPointsPerUnit(float value) noexcept;
    // Takes when the next frame shows on the display, in seconds of `platform::InputClock`, or 0 where the platform tells no time, for `VelocityTracker::findDragOffset`.
    void setRefresh(double seconds) noexcept {
        refresh = seconds;
    }
    void setSlop(float points) noexcept {
        slopPoints = points;
    }
    [[nodiscard]] float getDragSlop() const noexcept {
        return slopPoints / pointsPerUnit;
    }

    [[nodiscard]] bool hasDragArea() const noexcept {
        return dragArea != 0;
    }

    // Tells whether an area that scrolls won the finger in the arena of the GUI layer, so the innermost area takes the drag in the first frame that shows it past the slop instead of one frame later.
    void setScrollWon(bool value) noexcept {
        scrollWon = value;
    }

    // Whether the drag of the press, or of the press that lifted in this frame, moves an area or a surface of its chain.
    [[nodiscard]] bool isDragging(ItemStack::Id area) const noexcept;

    // The press of the frame, of the pointer of the UI or of the finger that the UI holds from it.
    [[nodiscard]] const Press& getPress() const noexcept {
        return press;
    }

    // Holds a finger from the pointer of the UI until it shows a tap or a drag, at a point in UI units that the system took at `seconds` of `platform::InputClock`. The areas follow it as they follow the pointer.
    void holdFinger(math::Vec2 point, double seconds) noexcept;

    void moveFinger(math::Vec2 point, double seconds) noexcept;

    // Lets another finger go on with the drag of the held finger from where it stands.
    void replaceFinger(math::Vec2 point, double seconds) noexcept;

    // Whether a finger scrolls an area that holds the point, so another finger that lands there goes on with the scroll.
    [[nodiscard]] bool isScrollingAt(math::Vec2 point) const noexcept {
        return dragArea != 0 && press.down && dragBounds.contains(point);
    }

    // Lets the held finger go as the system took its end at `seconds`, and returns whether it `lifted` and never travelled the slop, which makes it a tap.
    [[nodiscard]] bool releaseFinger(double seconds, bool lifted) noexcept;

    // The speed of the last held finger that lifted after it travelled and that no frame read yet, or nothing.
    [[nodiscard]] std::optional<math::Vec2> findLiftVelocity() const noexcept {
        return lifts.empty() ? std::nullopt : std::optional(lifts.back().velocity);
    }

    [[nodiscard]] bool isHoldingFinger() const noexcept {
        return held.has_value();
    }

    // Whether the frames still follow a finger that the UI held, which is down or lifted since the last frame read it.
    [[nodiscard]] bool isFollowingFinger() const noexcept {
        return held.has_value() || !lifts.empty();
    }

    // Whether the finger that the UI held lifted as a tap before this frame, which then presses what it tapped.
    [[nodiscard]] bool hasHeldTap() const noexcept {
        return heldTap;
    }

    // Whether a gesture of a wheel without phases lasts, which only a pause between its motions ends, so the frames keep counting the pause.
    [[nodiscard]] bool isWaitingForPause() const noexcept {
        return gesture && !phased && !fingers;
    }

    // Holds an item that the pointer drags, such as the lifted item of a collection or the entry of drag and drop, for the next frame, so it scrolls the areas it nears as a dragged item does.
    void carryItem() noexcept {
        carrying = true;
    }

    // Keeps every area from the drag of the press until it ends, once another gesture took the finger, such as the edge of a screen that goes back.
    void withholdPress() noexcept {
        withheld = press.down;
    }

    // Returns how far an area scrolls in this frame while the player drags an item within `edge` of one of its ends, toward its bottom or right end when positive. The `position` is how far the area shows from its top or left end, out of `maximum`.
    [[nodiscard]] float takeEdgeScroll(ItemStack::Id area, const math::Rect2D& bounds, bool horizontal, double position, double maximum, float edge);

  private:
    // An area that scrolls by the wheel, as it registered in a frame.
    struct Area {
        ItemStack::Id id = 0;
        math::Rect2D bounds;
        bool horizontal = false;
        double position = 0.0;
        double maximum = 0.0;
        bool hovered = false;
        bool centered = false;
    };

    // An area that scrolls under a dragged item, as it registered in a frame.
    struct EdgeArea {
        ItemStack::Id id = 0;
        math::Rect2D bounds;
        bool horizontal = false;
        double position = 0.0;
        double maximum = 0.0;
        float edge = 0.0F;
    };

    // A finger that the UI holds from its pointer, with where it pressed, where it is, where it was in the last frame and whether it travelled the slop.
    struct HeldFinger {
        math::Vec2 start;
        math::Vec2 position;
        math::Vec2 previous;
        double landed = 0.0;
        bool began = true;
        bool travelled = false;
    };

    // A held finger that lifted after it travelled, with that moment and its speeds then, which the next frames read.
    struct Lift {
        HeldFinger finger;
        double seconds = 0.0;
        math::Vec2 velocity;
        math::Vec2 settledVelocity;
    };

    // An area that would take a gesture, with whether the finger was past the slop along its axis as it offered.
    struct Offer {
        ItemStack::Id area = 0;
        float size = 0.0F;
        bool movable = false;
        bool horizontal = false;
        std::optional<DragRoom> room{};
        bool surface = false;
        bool travelled = false;
    };

    // An area of the chain of the drag, with its place among the areas that offered, which orders those of one size, its room as it will be once it moved by its share of this frame, whether it is a surface around the areas, whether it flings as the finger lifts and the fling that an inner area handed it.
    struct Link {
        ItemStack::Id area = 0;
        float size = 0.0F;
        std::size_t place = 0;
        DragRoom room;
        bool pulls = false;
        bool surface = false;
        double share = 0.0;
        bool flings = false;
        std::optional<Fling> handed{};
    };

    // A gesture ends once the wheel rests this long, or sooner once the pointer traveled away from where it last scrolled.
    static constexpr float kGesturePause = 0.35F;
    static constexpr float kPointerPause = 0.1F;
    static constexpr float kPointerTravel = 4.0F;

    // A gesture of a wheel without phases turns to the other axis once its motion goes across its axis this many times as far as along it, by at least these points of a trackpad.
    static constexpr float kTurnRatio = 2.0F;
    static constexpr float kTurnPoints = 16.0F;

    // Returns the smallest area that offered, among those that can move when any can, so an area inside another wins over it, and none when only surfaces offered.
    [[nodiscard]] static ItemStack::Id choose(std::span<const Offer> offers) noexcept;

    // Chooses the area of a gesture under the pointer among the areas of the frame before.
    void chooseArea();

    // Chooses the area that a dragged item scrolls among the areas of the frame before, with how fast it scrolls.
    void chooseEdge(math::Vec2 place);

    [[nodiscard]] static bool isEmpty(const Wheel& value) noexcept;

    void readPress(const PointerFrame& frame);

    // How long before `now` a press lifted at `seconds`, which is the time of the frame for a lift without a time.
    [[nodiscard]] float getAge(double seconds, double now) const noexcept;

    // The moment that the oldest lift counts to: the frame, or the landing of the finger that came after it and that a later frame reads.
    [[nodiscard]] double findLiftEnd() const noexcept;

    // The press of a held finger in this frame, from where the last frame read it.
    [[nodiscard]] static Press follow(HeldFinger& finger, math::Vec2 velocity, math::Vec2 offset = {}) noexcept;

    // Forms the chain of the area that took the drag from the areas that offered along its axis, the innermost first.
    void linkDrag();

    // Gives the drag to the area that won the finger in the frame that it landed in, and returns whether it did.
    [[nodiscard]] bool takeLanding(ItemStack::Id area);

    // Adds the areas around the innermost area of the chain that offered along its axis, the smaller ones first and the surface around them last.
    void linkAreasAround();

    // Shares the travel of the finger in this frame among the areas of the chain.
    void shareDrag();

    // The area of the chain that a drag moves past its end once no area has room, the outermost one unless one pulls.
    [[nodiscard]] Link& findStretchedLink(bool forward) noexcept;

    // Whether the finger travelled the slop along an axis and farther along it than across it.
    [[nodiscard]] bool isPastSlop(bool horizontal) const noexcept;

    // Chooses the area of the chain that flings as the finger lifts.
    void chooseFlinger() noexcept;

    [[nodiscard]] Link* findLink(ItemStack::Id area) noexcept;

    // The outermost area of the chain, which a surface around it is not, and the next area out of one, or null.
    [[nodiscard]] Link& getOutermostArea() noexcept;
    [[nodiscard]] Link* findAreaAround(ItemStack::Id area) noexcept;

    // Adds the wheel of the frame to the motion across the gesture and returns whether the gesture turned to the other axis.
    [[nodiscard]] bool trackTurn() noexcept;

    Wheel pending;
    Wheel wheel;
    Wheel delivered;
    Wheel waiting;
    Wheel crossing;
    bool pendingTouched = false;
    bool pendingLifted = false;
    bool touched = false;
    bool lifted = false;
    bool pendingPhased = false;
    bool pendingRotary = false;
    bool rotary = false;
    bool fingers = false;
    bool phased = false;
    bool gesture = false;
    bool vertical = true;
    ItemStack::Id wheelArea = 0;
    float quiet = 0.0F;
    std::optional<math::Vec2> pointer;
    std::optional<math::Vec2> wheelPointer;
    std::vector<Area> areas;
    std::vector<Area> previousAreas;
    std::vector<Offer> wheelOffers;
    Press press;
    std::optional<HeldFinger> held;
    std::vector<Lift> lifts;
    bool pendingHeldTap = false;
    bool heldTap = false;
    VelocityTracker heldTracker;
    VelocityTracker trackpad;
    math::Vec2 trackpadTravel;
    double trackpadTime = 0.0;
    ItemStack::Id dragArea = 0;
    bool dragHorizontal = false;
    bool caught = false;
    double dragGiven = 0.0;
    std::vector<Link> links;
    math::Vec2 dragOrigin;
    math::Rect2D dragBounds;
    float slopPoints = GestureArena::kSlopPoints;
    float pointsPerUnit = 1.0F;
    std::vector<Offer> dragOffers;
    bool carrying = false;
    bool itemDragged = false;
    bool withheld = false;
    bool scrollWon = false;
    float frameSeconds = 0.0F;
    double frameTime = 0.0;
    double refresh = 0.0;
    ItemStack::Id edgeArea = 0;
    float edgeFactor = 0.0F;
    std::vector<EdgeArea> edgeAreas;
    std::vector<EdgeArea> previousEdgeAreas;
};

} // namespace haylen::ui
