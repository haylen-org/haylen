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

#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/input/PointerEvent.hpp"

namespace haylen::ui {

// Decides what a pointer does once it goes down. Each pointer opens an arena whose members are the gestures that the nodes under it want, from the innermost node out, and one member wins. A member that claims the pointer at once wins, such as a touch stick. A finger that lands on content that glides catches it, so its area wins at once and nothing is pressed. A finger that travels past the slop along an axis goes to the innermost area that can scroll along that axis, so a drag that starts on a button scrolls the list, while the mouse and a pen drag a source of drag and drop past the slop. Any pointer that travels past the slop along an axis goes to the innermost surface that pans along that axis, such as a sheet or a message that a swipe sends away. A second finger on the screen cancels the presses of every finger whose arena no member won yet, so a pinch or a swipe never taps, and a finger that a control claimed counts for nothing there. A pointer held still for the long press duration goes to a long press, or for a finger to a source of drag and drop. A release before any of these makes the press a tap, and a flick that lifts past the slop before its area took it still gives the area the finger. The slop is in points of the screen, so a finger travels the same distance on every display, and the arena keeps its pointers and their members in fixed storage, so it never allocates.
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
    };

    static constexpr std::size_t kGestureCount = 8;

    // Why an arena ended: a member claimed the pointer, a finger caught gliding content, the pointer travelled past the slop, it was held for a long press, it was released, the presses were cancelled or the pointer ended, or no member wanted the pointer.
    enum class Reason : std::uint8_t {
        Claimed,
        Caught,
        Slop,
        LongPress,
        Released,
        Cancelled,
        Unwanted,
    };

    static constexpr std::size_t kReasonCount = 7;

    // A gesture that a node wants, and for an area that scrolls whether its content glides now.
    struct Member {
        Gesture gesture = Gesture::Tap;
        bool gliding = false;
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

    // How far a pointer travels, in points of the screen, before it drags instead of pressing.
    static constexpr float kSlopPoints = 12.0F;

    // The points of the screen in one UI unit, which turn the slop into UI units, and how long a pointer is held still for a long press, in seconds.
    void setPointsPerUnit(float value) noexcept;
    void setLongPressDuration(float seconds) noexcept {
        longPressDuration = seconds;
    }

    // The slop in UI units.
    [[nodiscard]] float getSlop() const noexcept {
        return kSlopPoints / pointsPerUnit;
    }

    // Opens the arena of a pointer that went down with the members of the nodes under it, from the innermost node out, and ends the arena of the same pointer that was still open. A decision names its winner by its place among these members.
    void open(const PointerEvent& down, std::span<const Member> members);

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

    [[nodiscard]] Arena* find(PointerEvent::Device device, std::uint64_t pointer) noexcept;
    [[nodiscard]] const Arena* find(PointerEvent::Device device, std::uint64_t pointer) const noexcept;

    // Returns the first member still in the arena of one of the gestures, from the innermost node out.
    [[nodiscard]] static std::optional<std::size_t> findAlive(const Arena& arena, std::initializer_list<Gesture> gestures) noexcept;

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
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::GestureArena::Gesture> {
    using Value = haylen::ui::GestureArena::Gesture;
    static constexpr std::array<std::pair<std::string_view, Value>, haylen::ui::GestureArena::kGestureCount> kNames{{
        {"tap", Value::Tap},
        {"longPress", Value::LongPress},
        {"dragSource", Value::DragSource},
        {"claim", Value::Claim},
        {"scrollHorizontal", Value::ScrollHorizontal},
        {"scrollVertical", Value::ScrollVertical},
        {"panHorizontal", Value::PanHorizontal},
        {"panVertical", Value::PanVertical},
    }};
    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::ui::GestureArena::Reason> {
    using Value = haylen::ui::GestureArena::Reason;
    static constexpr std::array<std::pair<std::string_view, Value>, haylen::ui::GestureArena::kReasonCount> kNames{{
        {"claimed", Value::Claimed},
        {"caught", Value::Caught},
        {"slop", Value::Slop},
        {"longPress", Value::LongPress},
        {"released", Value::Released},
        {"cancelled", Value::Cancelled},
        {"unwanted", Value::Unwanted},
    }};
    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
