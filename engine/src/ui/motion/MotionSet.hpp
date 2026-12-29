#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/motion/Transition.hpp"
#include "haylen/ui/style/ResolvedStyle.hpp"

namespace haylen::ui {

class Component;
class Context;

// The motion of the nodes of one GUI: the transitions of their styles, the slides of their layout and the flights of shared elements, each moving by a curve or a spring from the look on the screen. A node takes a slot of the pool while it moves and gives it back once it rests, and the slots keep their storage, so a motion that runs allocates nothing once it started.
class MotionSet final {
  public:
    // How a node that moves shows on top of its layout: moved, scaled around its center and faded, besides its style.
    struct Visual {
        math::Vec2 shift{};
        math::Vec2 scale{1.0F, 1.0F};
        float opacity = 1.0F;
    };

    static constexpr std::uint32_t kNoSlot = std::numeric_limits<std::uint32_t>::max();

    // The distance and the speed under which a spring rests at its target.
    static constexpr float kRestDistance = 0.001F;
    static constexpr float kRestSpeed = 0.01F;

    MotionSet() = default;
    MotionSet(const MotionSet&) = delete;
    MotionSet& operator=(const MotionSet&) = delete;

    // Moves the style of a node from the look on the screen to the target, by the transitions that the target gives each property. A spring keeps its speed when its target changes, and a property without a transition takes its target at once. Returns whether anything moves.
    bool moveStyle(Component& node, const ResolvedStyle& onScreen, const ResolvedStyle& target, bool reduced);

    // Moves the style of a node that appears from its look to appear from to its style. The time of the frame that made the node, which may have built a whole GUI, does not count, so the motion shows from its start.
    void appear(Component& node, const ResolvedStyle& target, bool reduced);

    // The look a node appears from or disappears to, which the node resolves into the slot before it moves to or from it.
    [[nodiscard]] ResolvedStyle& getEdgeStyle(Component& node);

    // Keeps the look on the screen of a node whose resolved styles it forgets, such as for a change of its class, so its next style moves from there.
    void holdStyle(Component& node, const ResolvedStyle& onScreen);

    // The look that a node held, or null.
    [[nodiscard]] const ResolvedStyle* findHeldStyle(const Component& node) const noexcept;

    // Ends the motion of the style of a node at its target, such as when the theme changes, which moves the whole UI by its own transition.
    void stopStyle(Component& node);

    // Slides a node from where it drew, an offset and a scale from its new place, to its new place.
    void moveLayout(Component& node, math::Vec2 offset, math::Vec2 scale, const Transition& transition, bool reduced);

    // Draws a node between the rectangle of its source and the place it takes in the area of its stack at rest, at a share from 0 at the source to 1 at that place, as the shared element of a change of screens that flies above both screens.
    void shareFrom(Component& node, const math::Rect2D& source, const math::Rect2D& area, float share);
    void setHidden(Component& node, bool hidden);

    // The area of the stack at rest of a node that flies, which its flight cuts to, or nothing.
    [[nodiscard]] std::optional<math::Rect2D> findFlightArea(const Component& node) const noexcept;

    // The area that the GUI draws in this frame, which a slide or a rise of its screen moves away from the area of its stack at rest.
    void setDrawnArea(const math::Rect2D& value) noexcept {
        drawnArea = value;
    }

    // Lets the node leave the GUI once its motion ends.
    void markDeparting(Component& node);
    [[nodiscard]] bool hasDeparted(const Component& node) const noexcept;

    // The ids of the nodes that still move before they leave the GUI.
    [[nodiscard]] std::set<std::string_view> getDeparting() const;

    // Gives back the slot of a node that goes away.
    void release(Component& node) noexcept;

    // Moves every motion by the time of the frame, marks the nodes that moved and asks for the next frame while anything moves.
    void advance(Context& context);

    [[nodiscard]] Visual getVisual(const Component& node) const noexcept;

    // Hands the nodes that listen the ends of their motions since the last call, those that finished and those that a new motion or a change of the theme broke off.
    void tellEnds(Context& context);

    // How many nodes move.
    [[nodiscard]] std::size_t getRunningCount() const noexcept;

    // One property of the node or of a part that moves to its style, for the tools: the place among the node and its parts, 0 for the node, the value of every style or the place of the style property of the kind that moves, with how it moves and the seconds it moved.
    struct Moving {
        std::size_t part = 0;
        Transition::Property property = Transition::Property::Background;
        std::optional<std::size_t> styleProperty{};
        Transition transition;
        float elapsed = 0.0F;
    };

    // Lists the properties of the node that move to its style.
    void collectMoving(const Component& node, std::vector<Moving>& out) const;

  private:
    // Where the numbers of a motion stand after a step: whether they still move and whether they passed the middle, where what has no number switches to its target.
    struct Progress {
        bool running = false;
        bool switched = false;
    };

    // How the offset of a spring from its target and its velocity after a step come from those before it.
    struct SpringStep {
        double offsetFromOffset = 1.0;
        double offsetFromVelocity = 0.0;
        double velocityFromOffset = 0.0;
        double velocityFromVelocity = 1.0;
    };

    // One property of one part, with its numbers in the number lists of the slot. A channel of a style property of the kind names its place among the style properties of the kind, and `property` names the value of every style that moves only without one.
    struct Channel {
        std::uint16_t part = 0;
        Transition::Property property = Transition::Property::Background;
        std::optional<std::uint16_t> styleProperty{};
        Transition transition;
        std::uint32_t first = 0;
        std::uint32_t count = 0;
        float elapsed = 0.0F;
        Progress progress{.running = true};
    };

    // The slide of the layout of a node: its shift on each axis, its scale on each axis and its opacity, which only reduced motion fades.
    struct LayoutMotion {
        static constexpr std::size_t kCount = 5;

        Transition transition;
        float elapsed = 0.0F;
        std::array<float, kCount> start{};
        std::array<float, kCount> end{};
        std::array<float, kCount> value{0.0F, 0.0F, 1.0F, 1.0F, 1.0F};
        std::array<float, kCount> velocity{};
        Progress progress;
    };

    // The flight of a shared element: the rectangle of its source as the change started, the area of its stack at rest and the share of the way it flew.
    struct Flight {
        math::Rect2D source;
        math::Rect2D area;
        float share = 0.0F;
    };

    struct Slot {
        Component* node = nullptr;
        ResolvedStyle from;
        ResolvedStyle target;
        ResolvedStyle shown;
        ResolvedStyle edge;
        std::vector<Channel> channels;
        std::vector<Channel> previous;
        std::vector<float> start;
        std::vector<float> end;
        std::vector<float> value;
        std::vector<float> velocity;
        std::vector<float> previousStart;
        std::vector<float> previousEnd;
        std::vector<float> previousValue;
        std::vector<float> previousVelocity;
        LayoutMotion layout;
        std::optional<Flight> flight;
        bool styleMoving = false;

        // The style that comes starts from the look of the motion that runs, so the properties whose target stays go on in their own time.
        bool goesOn = false;

        // The node appeared in the frame before, whose time went to building it, so the next step of its motion shows it where it starts.
        bool appearing = false;
        bool held = false;
        bool heldMoving = false;
        bool hidden = false;
        bool departing = false;
        bool departureStarted = false;
        bool departed = false;
    };

    // The end of a motion of a node that listens: the property that moved with its part, both named by the description of the kind, and whether it was broken off.
    struct End {
        Component* node = nullptr;
        std::string_view property;
        std::string_view part;
        bool cancelled = false;
    };

    // The name of the slide of the layout among the names of the properties.
    static constexpr std::string_view kLayoutName = "layout";

    [[nodiscard]] static End describeEnd(Component& node, const Channel& channel, bool cancelled);

    // Lists the motions of the style before the last change that the new ones do not carry on to the same target, before the ends that the change itself brought.
    void addBrokenEnds(Slot& slot, std::size_t firstEnd);
    [[nodiscard]] static bool carriesOn(const Slot& slot, const Channel& broken) noexcept;
    [[nodiscard]] Slot& acquire(Component& node);
    [[nodiscard]] Slot* findSlot(const Component& node) const noexcept;
    void addStyleChannels(Slot& slot, std::size_t part, bool reduced);
    void addPropertyChannels(Slot& slot, std::size_t part, bool reduced);
    static void addChannel(Slot& slot, Channel channel, std::span<const float> from, std::span<const float> to);

    // Carries a motion on where the last style left it.
    static void goOn(Slot& slot, const Channel& previous, Channel channel);
    [[nodiscard]] static Progress step(const Transition& transition, float& elapsed, std::span<const float> start, std::span<const float> end, std::span<float> value, std::span<float> velocity, float delta) noexcept;
    [[nodiscard]] static Progress stepCurve(const Transition& transition, float active, std::span<const float> start, std::span<const float> end, std::span<float> value, std::span<float> velocity, float delta) noexcept;
    [[nodiscard]] static SpringStep makeSpringStep(const Theme::SpringValues& spring, double time) noexcept;
    [[nodiscard]] static Progress stepSpring(const Transition& transition, float time, std::span<const float> start, std::span<const float> end, std::span<float> value, std::span<float> velocity) noexcept;
    static void scatterChannel(Slot& slot, const Channel& channel);
    static void markNode(Slot& slot, const Channel& channel);
    [[nodiscard]] static bool isResting(const Slot& slot) noexcept;
    void advanceSlot(Slot& slot, float delta);
    void releaseSlot(Slot& slot) noexcept;

    std::vector<std::unique_ptr<Slot>> slots;
    std::vector<std::uint32_t> freeSlots;
    std::vector<End> ends;
    std::vector<float> fromNumbers;
    std::vector<float> toNumbers;
    math::Rect2D drawnArea;
};

} // namespace haylen::ui
