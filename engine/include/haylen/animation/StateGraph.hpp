#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/animation/BlendTree.hpp"
#include "haylen/assets/SharedAsset.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/math/Easing.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::animation {

// The states of an animated character and the rules that move between them, checked once, which the animators of 2D and of 3D share, read from a description or a `.animgraph` file: parameters (numbers, booleans, triggers and vectors), states that play a clip, the points of a directional blend space, which places clips at the directions of a vector parameter, or a blend tree, submachines whose states join the graph under the path of the machine, such as `combat/slash`, and transitions with a condition, an exit time, a fade and a priority, from a state, from a machine or from any state of a machine. Conditions compare parameters with numbers and join them with `and`, `or` and `not`, parsed once, so a player evaluates them in C++, while a condition that they cannot express reads a parameter that a source of the player sets on `StateGraphPlayer::updating`.
class StateGraph final : public assets::SharedAsset<StateGraph> {
  public:
    static void describe(core::TypeBuilder<StateGraph>& type);

    // The `from` of a transition that leaves every other state of its machine, which is why no state takes this name.
    static constexpr std::string_view kAnyState = "any";

    // What joins the name of a machine and the names of its states into their paths.
    static constexpr char kPathSeparator = '/';

    enum class Kind : std::uint8_t {
        Number,
        Boolean,
        Trigger,
        Vector,
    };

    struct Parameter {
        std::string name;
        Kind kind = Kind::Number;
        std::array<float, 2> value{};

        // Where the parameter keeps its value among the values of a player, two places for a vector.
        std::size_t slot = 0;
    };

    // A clip of a blend space at a point of its vector parameter.
    struct Point {
        std::string clip;
        math::Vec2 at{};
    };

    // A state plays its clip, the clip of the point of its blend space whose direction lies nearest the direction of the vector parameter at the slot `by`, or the blend tree of the graph at the index `tree`. Its name is its path, with the names of the machines that hold it in front.
    struct State {
        std::string name;
        std::string clip{};
        std::vector<Point> points{};
        std::optional<std::size_t> by{};
        std::optional<std::size_t> tree{};
    };

    // A machine whose states are the states of the graph from `first` to before `end`, entered at its initial state, where the first machine is the whole graph, named by an empty path.
    struct Machine {
        std::string name;
        std::size_t first = 0;
        std::size_t end = 0;
        std::size_t initial = 0;
    };

    // A node of a parsed condition: a comparison of two operands, a joint of two conditions, a negation, a parameter or a number.
    struct Term {
        enum class Op : std::uint8_t {
            Constant,
            Value,
            Not,
            And,
            Or,
            Equal,
            NotEqual,
            Less,
            LessEqual,
            Greater,
            GreaterEqual,
        };

        Op op = Op::Constant;
        float constant = 0.0F;
        std::size_t slot = 0;
        std::size_t left = 0;
        std::size_t right = 0;
    };

    // How a target that blends clips crossfades into the clip of a state: over the seconds, with the share of the new clip following the curve, and, with `sync`, with the new clip entering at the share of one pass that the clip before reached and the clip before following the new clip at the same share until the fade ends, so a walk turns into a run in step.
    struct Fade {
        float seconds = 0.0F;
        math::Easing::Type curve = math::Easing::Type::Linear;
        bool sync = false;
    };

    // A transition from the states from `first` to before `end`, which are one state, the states of a machine, or every other state of a machine with `fromAny`, which fires when its condition holds, which is always without a condition, and once the clip of the state has played the exit time, a share of one pass. The transitions of a graph keep the order a player tries them in: the higher priority first, then the transitions of an outer machine, then the order of the description.
    struct Transition {
        std::size_t first = 0;
        std::size_t end = 0;
        bool fromAny = false;
        std::size_t to = 0;
        std::optional<std::size_t> condition{};
        std::vector<std::size_t> triggers{};
        float exitTime = 0.0F;
        Fade fade{};
        std::int64_t priority = 0;

        // Whether the transition leaves the state.
        [[nodiscard]] bool leaves(std::size_t state) const noexcept {
            return state >= first && state < end && !(fromAny && state == to);
        }
    };

    // Reads a description, a table that a script hands over or a `.animgraph` file. Throws `std::invalid_argument` through the reader, which names the state, the transition or the parameter at fault.
    [[nodiscard]] static StateGraph parse(const core::JsonReader& description);

    [[nodiscard]] const std::vector<Parameter>& getParameters() const noexcept {
        return parameters;
    }
    [[nodiscard]] const std::vector<State>& getStates() const noexcept {
        return states;
    }
    [[nodiscard]] const std::vector<Transition>& getTransitions() const noexcept {
        return transitions;
    }
    [[nodiscard]] const std::vector<Machine>& getMachines() const noexcept {
        return machines;
    }
    [[nodiscard]] const std::vector<BlendTree>& getTrees() const noexcept {
        return trees;
    }
    [[nodiscard]] std::size_t getInitial() const noexcept {
        return initial;
    }
    [[nodiscard]] std::size_t getValueCount() const noexcept {
        return valueCount;
    }

    [[nodiscard]] const Parameter* findParameter(std::string_view name) const noexcept;

    // The state of the path, or the state that the machine of the path enters, or nothing.
    [[nodiscard]] std::optional<std::size_t> findState(std::string_view name) const noexcept;

    // The fewest transitions that lead from a state to another, in order, whatever their conditions say, or nothing when none leads there.
    [[nodiscard]] std::optional<std::vector<std::size_t>> findRoute(std::size_t from, std::size_t to) const;

    // Returns whether a parsed condition holds for the values of a player.
    [[nodiscard]] bool evaluate(std::size_t condition, const std::vector<float>& values) const noexcept;

    // Returns the point of a blend space whose direction lies nearest the direction of its vector, keeping the current point while the vector is zero or lies less than a margin nearer another point, which avoids flicker between two points.
    [[nodiscard]] std::size_t pickPoint(const State& state, const std::vector<float>& values, std::size_t current) const noexcept;

    // Returns the point of a blend space whose direction lies nearest a direction, or its first point for a direction of zero.
    [[nodiscard]] static std::size_t nearestPoint(const State& state, math::Vec2 direction) noexcept;

    // Every clip the states and their blend trees play, once each.
    [[nodiscard]] std::vector<std::string> getClipNames() const;

    // Replaces the description with `fresh`, as the reload of a changed `.animgraph` file does, once every player of the graph checked that its target plays `fresh`, and then moves each player to it, as `StateGraphPlayer` says. Throws the error of the first player that refuses `fresh`, which leaves the graph and its players as they were.
    void replace(StateGraph fresh);

    // Connects a slot to `replace`, which hears the description that comes before anything changes and throws to refuse it, the description that went once the graph holds the new one, or that every player follows the new one, until its owner ends.
    core::Connection onChecking(core::Signal<const StateGraph&>::Slot slot, core::Signal<const StateGraph&>::Options options = {}) const;
    core::Connection onReplaced(core::Signal<const StateGraph&>::Slot slot, core::Signal<const StateGraph&>::Options options = {}) const;
    core::Connection onFollowed(core::Signal<>::Slot slot, core::Signal<>::Options options = {}) const;

  private:
    // The slots of the players of the graph, which a replaced description leaves with the graph.
    struct Listeners {
        core::Signal<const StateGraph&> checking;
        core::Signal<const StateGraph&> replaced;
        core::Signal<> followed;
    };

    // The margin of `pickPoint`, as a share of the angle between the current point and the point nearest it, so a vector turns an eighth of the way past the middle between two points of four before the point changes.
    static constexpr float kHysteresis = 0.25F;

    // The angle between two directions, from 0 to pi.
    [[nodiscard]] static float angleBetween(float first, float second) noexcept;

    // Reads conditions in the grammar of transitions from left to right.
    class Parser;

    // Reads the states and transitions of machines, which nest.
    class Reader;

    [[nodiscard]] float valueOf(std::size_t term, const std::vector<float>& values) const noexcept;

    std::vector<Parameter> parameters;
    std::vector<State> states;
    std::vector<Transition> transitions;
    std::vector<Machine> machines;
    std::vector<BlendTree> trees;
    std::vector<Term> terms;
    std::size_t initial = 0;
    std::size_t valueCount = 0;
    std::unique_ptr<Listeners> listeners = std::make_unique<Listeners>();
};

} // namespace haylen::animation

namespace haylen::core {

template <> struct EnumNames<haylen::animation::StateGraph::Kind> : EnumTable<haylen::animation::StateGraph::Kind> {
    static constexpr std::array<Entry, 4> kNames{{{"number", Value::Number}, {"boolean", Value::Boolean}, {"trigger", Value::Trigger}, {"vector", Value::Vector}}};
};

} // namespace haylen::core
