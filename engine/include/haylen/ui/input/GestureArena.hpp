#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/input/PointerEvent.hpp"

namespace haylen::ui {

// Decides what a pointer does once it goes down. Each pointer opens an arena whose members are the gestures that the nodes under it want, from the innermost node out, and one member wins. A member that claims the pointer at once wins, such as a touch stick. A finger that lands on content that glides catches it, so its area wins at once and nothing is pressed. A finger, or a pen that touches the screen where no area turns the scrolling of pens off, travels past the slop along an axis to the innermost area that can scroll along that axis, so a drag that starts on a button scrolls the list, while the mouse and a precise pen drag a source of drag and drop past the slop. Any pointer that travels past the slop along an axis goes to the innermost surface that pans along that axis, such as a sheet or a message that a swipe sends away. A pointer that travels past the slop where no area or surface moves along its way and no source drags goes to the innermost node that hears swipes, such as a row that a swipe throws away inside a list that scrolls the other way. A second finger that lands on a node that pinches while the first finger holds a press on that node makes a pinch, which takes both fingers from every other node. Otherwise a second finger on the screen cancels the presses of every finger whose arena no member won yet, so a pinch or a swipe never taps, and a finger that a control claimed counts for nothing there. A pointer held still for the long press duration goes to the innermost long press or source of drag and drop, where the mouse and a precise pen, which drag a source once they move, rest on it without any of the two unless the node of the source hears long presses too. A release before any of these makes the press a tap, and a flick that lifts past the slop before its area took it still gives the area the finger. The slop is in points of the screen, so a finger travels the same distance on every display, and the arena keeps its pointers and their members in fixed storage, so it never allocates.
class GestureArena final {
  public:
    enum class Gesture : std::uint8_t {
        Tap,
        LongPress,
        DragSource,
        Claim,
        ScrollHorizontal,
        ScrollVertical,
        PanHorizontal,
        PanVertical,
        Pinch,
        Swipe,
    };

    static constexpr std::size_t kGestureCount = 10;

    // Why an arena ended: a member claimed the pointer, a finger caught gliding content, the pointer travelled past the slop, it was held for a long press, it was released, the presses were cancelled or the pointer ended, no member wanted the pointer, or a second finger made a pinch with it.
    enum class Reason : std::uint8_t {
        Claimed,
        Caught,
        Slop,
        LongPress,
        Released,
        Cancelled,
        Unwanted,
        Pinched,
    };

    static constexpr std::size_t kReasonCount = 8;

    // A gesture that a node wants, for an area that scrolls whether its content glides now, for a source of drag and drop whether the mouse and a precise pen that rest on it take it too, as a finger does, and for a pan the side it goes to, 1 toward the right or the bottom, -1 toward the left or the top and 0 for both.
    struct Member {
        Gesture gesture = Gesture::Tap;
        bool gliding = false;
        bool rests = false;
        int side = 0;
    };

    // How an arena ended, with the place of the member that won among the members it opened with, or nothing when no member won.
    struct Decision {
        std::uint64_t pointer = 0;
        PointerEvent::Device device = PointerEvent::Device::Mouse;
        std::optional<std::size_t> winner{};
        Gesture gesture = Gesture::Tap;
        Reason reason = Reason::Unwanted;
    };

    // The pointers that hold an arena at the same time and the members an arena keeps, from the innermost node out, which leaves out the members past them.
    static constexpr std::size_t kMaxPointers = 10;
    static constexpr std::size_t kMaxMembers = 16;

    // How far a pointer travels, in points of the screen, before it drags instead of pressing, where the system tells no slop of its own.
    static constexpr float kSlopPoints = 12.0F;

    // The points of the screen in one UI unit, which turn the slop into UI units, and how long a pointer is held still for a long press, in seconds.
    void setPointsPerUnit(float value) noexcept;
    void setLongPressDuration(float seconds) noexcept {
        longPressDuration = seconds;
    }

    // The slop in UI units.
    [[nodiscard]] float getSlop() const noexcept {
        return slopPoints / pointsPerUnit;
    }
    void setSlop(float points) noexcept {
        slopPoints = points;
    }

    // The slop in points of the screen that the system tells, or `kSlopPoints` where it tells none, as a 0 does.
    [[nodiscard]] static float chooseSlop(float told) noexcept {
        return told > 0.0F ? told : kSlopPoints;
    }

    // Opens the arena of a pointer that went down with the members of the nodes under it, from the innermost node out, and ends the arena of the same pointer that was still open. A decision names its winner by its place among these members.
    void open(const PointerEvent& down, std::span<const Member> members);

    // Opens the arena of a finger that went down with the members of the nodes under it, decided for the pinch member at `member`, and decides the arena of the finger `partner` that is already down for its pinch member at `partnerMember` while no member won it yet. Both members are the pinch of one node.
    void pinch(const PointerEvent& down, std::span<const Member> members, std::size_t member, std::uint64_t partner, std::size_t partnerMember);

    // Follows a pointer that moved, and ends its arena once a member wins by the slop.
    void move(const PointerEvent& event);

    // Ends the arena of a pointer that went up or was cancelled.
    void close(const PointerEvent& event);

    // Gives the pointers held still long enough to their long presses, at the real time of the UI in seconds.
    void advance(double seconds);

    // The arenas that ended since the decisions were last cleared, in the order they ended. One call ends at most one arena of each pointer.
    [[nodiscard]] std::span<const Decision> getDecisions() const noexcept {
        return std::span(decisions.data(), decisionCount);
    }
    void clearDecisions() noexcept {
        decisionCount = 0;
    }

    // Whether the pointer holds an arena that no member won yet, and the member that won its arena.
    [[nodiscard]] bool isUndecided(PointerEvent::Device device, std::uint64_t pointer) const noexcept;
    [[nodiscard]] std::optional<std::size_t> getWinner(PointerEvent::Device device, std::uint64_t pointer) const noexcept;

    // Whether an arena waits for the time of a long press, so the UI keeps asking for frames.
    [[nodiscard]] bool isWaiting() const noexcept;

    // Ends every arena without a decision, such as when the UI stops.
    void reset() noexcept;

  private:
    struct Arena {
        bool open = false;
        bool finger = false;
        bool decided = false;
        bool travelled = false;
        std::uint64_t pointer = 0;
        PointerEvent::Device device = PointerEvent::Device::Mouse;
        math::Vec2 start;
        double started = 0.0;
        std::optional<std::size_t> winner{};
        std::size_t count = 0;
        std::array<Member, kMaxMembers> members{};
        std::array<bool, kMaxMembers> alive{};
    };

    // Fills a free arena for a pointer that went down, after the arena of the same pointer that was still open ends, or returns null when every arena is in use.
    [[nodiscard]] Arena* start(const PointerEvent& down, std::span<const Member> members);
    [[nodiscard]] Arena* find(PointerEvent::Device device, std::uint64_t pointer) noexcept;
    [[nodiscard]] const Arena* find(PointerEvent::Device device, std::uint64_t pointer) const noexcept;

    // Returns the first member still in the arena of one of the gestures, from the innermost node out.
    [[nodiscard]] static std::optional<std::size_t> findAlive(const Arena& arena, std::initializer_list<Gesture> gestures) noexcept;

    // Returns the innermost node that hears swipes once the travel passes the slop along an axis.
    [[nodiscard]] std::optional<std::size_t> findSwipe(const Arena& arena, math::Vec2 travel) const noexcept;

    // Returns the member that a pointer held still goes to, or nothing while no member waits for one.
    [[nodiscard]] static std::optional<std::size_t> findHeld(const Arena& arena) noexcept;

    // Returns the innermost area or surface that the travel moves past the slop along its axis.
    [[nodiscard]] std::optional<std::size_t> findAxis(const Arena& arena, math::Vec2 travel) const noexcept;
    [[nodiscard]] static bool isAxis(Gesture gesture) noexcept;
    [[nodiscard]] static bool isPress(Gesture gesture) noexcept;

    // Cancels the presses of every finger whose arena no claim won, once a second finger shares the screen.
    void shareFingers();
    void cancelPresses(Arena& arena);
    void decide(Arena& arena, std::optional<std::size_t> winner, Reason reason);

    std::array<Arena, kMaxPointers> arenas{};
    std::array<Decision, kMaxPointers> decisions{};
    std::size_t decisionCount = 0;
    float pointsPerUnit = 1.0F;
    float longPressDuration = 0.5F;
    float slopPoints = kSlopPoints;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::GestureArena::Gesture> : EnumTable<haylen::ui::GestureArena::Gesture> {
    static constexpr std::array<Entry, haylen::ui::GestureArena::kGestureCount> kNames{{
        {"tap", Value::Tap},
        {"longPress", Value::LongPress},
        {"dragSource", Value::DragSource},
        {"claim", Value::Claim},
        {"scrollHorizontal", Value::ScrollHorizontal},
        {"scrollVertical", Value::ScrollVertical},
        {"panHorizontal", Value::PanHorizontal},
        {"panVertical", Value::PanVertical},
        {"pinch", Value::Pinch},
        {"swipe", Value::Swipe},
    }};
};

template <> struct EnumNames<haylen::ui::GestureArena::Reason> : EnumTable<haylen::ui::GestureArena::Reason> {
    static constexpr std::array<Entry, haylen::ui::GestureArena::kReasonCount> kNames{{
        {"claimed", Value::Claimed},
        {"caught", Value::Caught},
        {"slop", Value::Slop},
        {"longPress", Value::LongPress},
        {"released", Value::Released},
        {"cancelled", Value::Cancelled},
        {"unwanted", Value::Unwanted},
        {"pinched", Value::Pinched},
    }};
};

} // namespace haylen::core
