#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/nodes/BehaviorGraph3D.hpp"
#include "haylen/3d/nodes/BehaviorTarget3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::nodes3d {

// Runs one behavior graph on one target, such as a placed copy of a model, with the variables, the delays, the interpolations and the animations of that copy alone. An update runs the start of the graph once, the events that arrived since the last update, the tick, the interpolations, the delays that are due and the animations, in this order, and an event that the graph sends itself while its events run waits for the next update, so a graph that answers itself runs once in a frame. Values travel without allocating once the lists of the player reached their size.
class BehaviorPlayer3D final {
  public:
    // The events that wait for the next update at most before the player takes no more of the app.
    static constexpr std::size_t kMaxWaiting = 16384;

    struct Options {
        // The operations that one update runs before it stops the graph with a problem, which bounds a loop of the graph that never ends.
        std::size_t maxOperations = 262144;

        // The delays that wait at once, and the interpolations of variables and those of properties that run at once, past which the graph takes the flow for errors of the operation. They are 1 or more.
        std::size_t maxDelays = 4096;
        std::size_t maxInterpolations = 4096;

        // The seed of the random numbers of the graph.
        std::uint64_t seed = 0x9E3779B97F4A7C15ULL;
    };

    // A press of the person on a node of the model, with the pointer that pressed and the place and the start of its ray in the space of the scene of the file when it has them.
    struct Selection {
        std::size_t node = 0;
        std::int32_t controller = 0;
        std::optional<math::Vec3> point{};
        std::optional<math::Vec3> origin{};
    };

    // How a value moves to its target: over the seconds along a cubic Bezier curve from (0, 0) to (1, 1) with two control points.
    struct Motion {
        double duration = 0.0;
        math::Vec2 first{};
        math::Vec2 second{1.0F, 1.0F};
        bool slerp = false;
    };

    // The target must outlive the player. Throws `std::invalid_argument` for limits of 0.
    BehaviorPlayer3D(std::shared_ptr<const BehaviorGraph3D> source, BehaviorTarget3D& object, const Options& settings);
    BehaviorPlayer3D(std::shared_ptr<const BehaviorGraph3D> source, BehaviorTarget3D& object) : BehaviorPlayer3D(std::move(source), object, Options{}) {}

    BehaviorPlayer3D(const BehaviorPlayer3D&) = delete;
    BehaviorPlayer3D& operator=(const BehaviorPlayer3D&) = delete;

    // Moves the graph on by the seconds since the last update. It does nothing once the graph has a problem.
    void update(double seconds);

    // Why the graph stopped, such as a loop past the limit of the operations of an update, or empty while it runs.
    [[nodiscard]] const std::string& getProblem() const noexcept {
        return problem;
    }

    [[nodiscard]] const BehaviorGraph3D& getGraph() const noexcept {
        return *graph;
    }
    [[nodiscard]] BehaviorTarget3D& getTarget() const noexcept {
        return target;
    }

    // The seconds that the graph ran.
    [[nodiscard]] double getTime() const noexcept {
        return now;
    }

    // Whether the next update moves the graph by itself: before its start, while a node of it hears every tick, and while an event, a delay, an interpolation or an animation runs. A graph that waits for the person or the app moves nothing.
    [[nodiscard]] bool isMoving() const noexcept;

    // The values of the sockets of an event before anything sets them, in the order of the graph.
    [[nodiscard]] std::span<const BehaviorValue3D> getEventValues(std::size_t event) const;

    // Queues an event of the app for the next update, with a value for every socket of the event. Throws `std::invalid_argument` for an event that the graph lacks and for a value of another type, and `std::logic_error` once `kMaxWaiting` events wait, as those of an app that goes on sending to a graph that rests.
    void emit(std::size_t event, std::span<const BehaviorValue3D> values);

    // Queues a press on a node, which the node and then each node that holds it hear.
    void select(const Selection& selection);

    // Queues the node under a pointer, or none, which the nodes that the pointer left and those that it entered hear. The node that the pointer is over already queues nothing.
    void hover(std::int32_t controller, std::optional<std::size_t> node);

    [[nodiscard]] const BehaviorValue3D& getVariable(std::size_t variable) const {
        return variables.at(variable);
    }

    // Sets a variable and ends the interpolation that moves it. Throws `std::invalid_argument` for a variable that the graph lacks and for a value of another type.
    void setVariable(std::size_t variable, const BehaviorValue3D& value);

    // What the operations of the graph do, besides the calls above.

    // Sends an event of the graph to its own nodes in the next update and to the target at once.
    void send(std::size_t event, std::span<const BehaviorValue3D> values);

    // Moves a variable or a property to a value, and then activates a flow. Return `false` for a motion that cannot run, such as one of a negative duration, and past the limit of the interpolations.
    [[nodiscard]] bool interpolateVariable(std::size_t variable, const BehaviorValue3D& value, const Motion& motion, BehaviorGraph3D::Flow done);
    [[nodiscard]] bool interpolateProperty(const BehaviorTarget3D::Property& property, const BehaviorValue3D& value, const Motion& motion, BehaviorGraph3D::Flow done);

    // Activates a flow after the seconds, for the node that schedules it. Returns a null reference for a duration that is negative or not finite and past the limit of the delays.
    [[nodiscard]] BehaviorReference3D addDelay(std::uint32_t node, double duration, BehaviorGraph3D::Flow done);
    void cancelDelay(const BehaviorReference3D& delay);
    void cancelDelays(std::uint32_t node);

    // Plays an animation from one time to another on its endless timeline, on which it repeats, at a speed above 0, backward to an earlier time, and then activates a flow. They return `false` for an animation that the target lacks and for times or a speed that nothing can play.
    [[nodiscard]] bool startAnimation(const BehaviorReference3D& animation, double start, double end, double speed, BehaviorGraph3D::Flow done);
    [[nodiscard]] bool stopAnimation(const BehaviorReference3D& animation);
    [[nodiscard]] bool stopAnimationAt(const BehaviorReference3D& animation, double time, BehaviorGraph3D::Flow done);

    // Keeps the nodes that have not heard an event yet from hearing it: those that hold the node of the event, or with `immediate` every one.
    void stopPropagation(const BehaviorReference3D& event, bool immediate);

    // The property that a pointer names, those of the graph itself included, such as the playhead of an animation, or none.
    [[nodiscard]] std::optional<BehaviorTarget3D::Property> findProperty(std::string_view pointer);
    [[nodiscard]] BehaviorValue3D getProperty(const BehaviorTarget3D::Property& property);

    // Sets a writable property and ends the interpolation that moves it.
    void setProperty(const BehaviorTarget3D::Property& property, const BehaviorValue3D& value);

    [[nodiscard]] math::Random& getRandom() noexcept {
        return random;
    }

  private:
    friend class BehaviorCall3D;

    // The properties that the player holds itself.
    enum class Own : std::uint8_t {
        Playing,
        FirstKey,
        LastKey,
        Playhead,
        VirtualPlayhead,
        Delay,
        Event,
        MaxAnimations,
        MaxDelays,
        MaxPropertyInterpolations,
        MaxVariableInterpolations,
    };

    // The properties of an animation and the bounds of the player after `/extensions/KHR_interactivity/`, as the pointers of the extension name them.
    class AnimationPaths final : public core::EnumTable<Own, AnimationPaths> {
      public:
        static constexpr std::array<Entry, 5> kNames{{{"isPlaying", Own::Playing}, {"minTime", Own::FirstKey}, {"maxTime", Own::LastKey}, {"playhead", Own::Playhead}, {"virtualPlayhead", Own::VirtualPlayhead}}};
    };

    class LimitPaths final : public core::EnumTable<Own, LimitPaths> {
      public:
        static constexpr std::array<Entry, 4> kNames{{{"limits/maxActiveAnimations", Own::MaxAnimations}, {"limits/maxActiveDelays", Own::MaxDelays}, {"limits/maxActivePropertyInterpolations", Own::MaxPropertyInterpolations}, {"limits/maxActiveVariableInterpolations", Own::MaxVariableInterpolations}}};
    };

    // One activation that waits: an input flow of a node, or a node that goes on with one of its steps.
    struct Step {
        std::uint32_t node = 0;
        std::uint32_t entry = 0;
        std::uint32_t step = 0;
    };

    struct Interpolation {
        std::uint64_t number = 0;
        std::size_t variable = 0;
        BehaviorTarget3D::Property property{};
        double start = 0.0;
        Motion motion{};
        BehaviorValue3D from{};
        BehaviorValue3D to{};
        BehaviorGraph3D::Flow done{};
    };

    struct Delay {
        double time = 0.0;
        std::uint64_t number = 0;
        std::uint32_t node = 0;
        BehaviorGraph3D::Flow done{};
    };

    // An animation of the target, with the times on its endless timeline.
    struct Animation {
        bool playing = false;
        std::uint64_t number = 0;
        double created = 0.0;
        double start = 0.0;
        double end = 0.0;
        double stop = 0.0;
        double speed = 1.0;
        BehaviorGraph3D::Flow endDone{};
        BehaviorGraph3D::Flow stopDone{};
        double playhead = 0.0;
        double virtualPlayhead = 0.0;
    };

    // An event that waits for the next update, whose values start at a place among the waiting values. A hover holds a node only while the pointer is over one.
    struct Waiting {
        BehaviorGraph3D::Trigger::Kind kind = BehaviorGraph3D::Trigger::Kind::Event;
        std::size_t event = 0;
        std::size_t firstValue = 0;
        std::optional<std::size_t> node{};
        std::int32_t controller = 0;
        std::array<BehaviorValue3D, 2> ray{};
    };

    // The property that a node found last, with its pointer, so a pointer that stays the same is found once.
    struct Found {
        std::string pointer{};
        BehaviorTarget3D::Property property{};
    };

    [[nodiscard]] BehaviorValue3D resolve(const BehaviorGraphData3D::Constant& constant);
    [[nodiscard]] std::optional<BehaviorTarget3D::Property> findOwnProperty(std::string_view pointer) const;
    [[nodiscard]] BehaviorValue3D getOwnProperty(const BehaviorTarget3D::Property& property) const;
    [[nodiscard]] static BehaviorTarget3D::Property makeOwn(Own own, std::uint64_t index, BehaviorValue3D::Type type) noexcept;

    void deliverWaiting();
    void deliverSelection(const Waiting& event);
    void deliverHover(const Waiting& event);

    // Lists a node with every node that holds it, from the node up.
    void listHolders(std::optional<std::size_t> node, std::vector<std::size_t>& holders) const;
    void climb(BehaviorGraph3D::Trigger::Kind kind, std::int32_t controller, std::optional<std::size_t> from, const std::vector<std::size_t>& holders);
    void checkNode(std::size_t node) const;
    void queue(std::size_t event, std::span<const BehaviorValue3D> values);
    void checkEvent(std::size_t event, std::span<const BehaviorValue3D> values) const;

    // The number of a new event, whose propagation nothing stopped yet.
    [[nodiscard]] BehaviorValue3D beginEvent();

    // Activates the nodes that hear an event, in the order of the graph, each with the values as its outputs.
    void fire(BehaviorGraph3D::Trigger::Kind kind, std::size_t index, std::span<const BehaviorValue3D> values);

    // Runs a flow with everything that it activates.
    void run(BehaviorGraph3D::Flow flow);

    // Brings the outputs of a node without flows up to date with those of the nodes that it reads.
    void evaluate(std::uint32_t node);
    [[nodiscard]] bool isStale(std::uint32_t node) const noexcept;
    [[nodiscard]] bool countOperation(std::uint32_t node);

    [[nodiscard]] static bool isPlayable(const Motion& motion) noexcept;
    void advance(std::vector<Interpolation>& interpolations, bool ofVariables);
    void applyDelays();
    void advanceAnimations();

    // Shows an animation at a time of its endless timeline.
    void showAnimation(std::size_t index, double time);
    [[nodiscard]] bool holdsAnimation(const BehaviorReference3D& animation) const noexcept;

    std::shared_ptr<const BehaviorGraph3D> graph;
    BehaviorTarget3D& target;
    Options options;
    math::Random random;
    double now = 0.0;
    double lastTick = 0.0;
    bool started = false;
    bool ticked = false;
    std::string problem;

    std::vector<BehaviorValue3D> values;
    std::vector<BehaviorValue3D> variables;
    std::vector<std::int64_t> state;
    std::vector<std::vector<BehaviorValue3D>> eventValues;

    // The activation that each node was evaluated in, and the current one, so a node without flows runs at most once between two activations.
    std::vector<std::uint64_t> evaluated;
    std::uint64_t activation = 1;
    std::size_t operations = 0;
    std::vector<Step> steps;
    std::vector<std::uint32_t> pending;

    std::uint64_t nextNumber = 1;
    std::uint64_t currentEvent = 0;
    bool stopped = false;
    bool stoppedAtOnce = false;

    std::vector<Interpolation> variableInterpolations;
    std::vector<Interpolation> propertyInterpolations;
    std::vector<std::uint64_t> running;
    std::vector<Delay> delays;
    std::vector<Animation> animations;
    std::size_t playingCount = 0;

    std::vector<Waiting> waiting;
    std::vector<BehaviorValue3D> waitingValues;
    std::vector<Waiting> delivering;
    std::vector<BehaviorValue3D> deliveringValues;

    // The node under each pointer that hovered one, by the number of the pointer.
    std::vector<std::pair<std::int32_t, std::size_t>> hovered;
    std::vector<std::size_t> leaving;
    std::vector<std::size_t> entering;

    std::vector<Found> found;
    std::vector<BehaviorValue3D> collected;
    std::string pointerText;
};

} // namespace haylen::nodes3d
