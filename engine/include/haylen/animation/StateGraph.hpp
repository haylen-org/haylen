#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Easing.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::animation {

// The states of an animated character and the rules that move between them, checked once, which the animators of 2D and of 3D share: parameters (numbers, booleans, triggers and vectors), states that play a clip or a blend space, which places clips at the directions of a vector parameter, and transitions with a condition, an exit time and a fade, from a state or from any state. Conditions compare parameters with numbers and join them with `and`, `or` and `not`, parsed once, so a player evaluates them in C++, while a condition that they cannot express reads a parameter that a source of the player sets on `StateGraphPlayer::updating`.
class StateGraph final {
  public:
    // The `from` of a transition that leaves every other state, which is why no state takes this name.
    static constexpr std::string_view kAnyState = "any";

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

    // A state plays its clip, or the clip of the point of its blend space whose direction lies nearest the direction of the vector parameter at the slot `by`.
    struct State {
        std::string name;
        std::string clip{};
        std::vector<Point> points{};
        std::optional<std::size_t> by{};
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

    // A transition from a state, or from any other state without one, which fires when its condition holds, which is always without a condition, and once the clip of the state has played the exit time, a share of one pass.
    struct Transition {
        std::optional<std::size_t> from;
        std::size_t to = 0;
        std::optional<std::size_t> condition;
        std::vector<std::size_t> triggers;
        float exitTime = 0.0F;
        Fade fade{};
    };

    // Reads a description and throws `std::invalid_argument` with a sentence that names the state, the transition or the parameter at fault.
    [[nodiscard]] static StateGraph parse(const core::Json& description);

    [[nodiscard]] const std::vector<Parameter>& getParameters() const noexcept {
        return parameters;
    }
    [[nodiscard]] const std::vector<State>& getStates() const noexcept {
        return states;
    }
    [[nodiscard]] const std::vector<Transition>& getTransitions() const noexcept {
        return transitions;
    }
    [[nodiscard]] std::size_t getInitial() const noexcept {
        return initial;
    }
    [[nodiscard]] std::size_t getValueCount() const noexcept {
        return valueCount;
    }

    [[nodiscard]] const Parameter* findParameter(std::string_view name) const noexcept;
    [[nodiscard]] std::optional<std::size_t> findState(std::string_view name) const noexcept;

    // Returns whether a parsed condition holds for the values of a player.
    [[nodiscard]] bool evaluate(std::size_t condition, const std::vector<float>& values) const noexcept;

    // Returns the point of a blend space whose direction lies nearest the direction of its vector, keeping the current point while the vector is zero or lies less than a margin nearer another point, which avoids flicker between two points.
    [[nodiscard]] std::size_t pickPoint(const State& state, const std::vector<float>& values, std::size_t current) const noexcept;

    // Returns the point of a blend space whose direction lies nearest a direction, or its first point for a direction of zero.
    [[nodiscard]] static std::size_t nearestPoint(const State& state, math::Vec2 direction) noexcept;

    // Every clip the states play, once each.
    [[nodiscard]] std::vector<std::string> getClipNames() const;

  private:
    // The margin of `pickPoint`, as a share of the angle between the current point and the point nearest it, so a vector turns an eighth of the way past the middle between two points of four before the point changes.
    static constexpr float kHysteresis = 0.25F;

    // The angle between two directions, from 0 to pi.
    [[nodiscard]] static float angleBetween(float first, float second) noexcept;

    // Reads conditions in the grammar of transitions from left to right.
    class Parser;

    [[nodiscard]] float valueOf(std::size_t term, const std::vector<float>& values) const noexcept;

    std::vector<Parameter> parameters;
    std::vector<State> states;
    std::vector<Transition> transitions;
    std::vector<Term> terms;
    std::size_t initial = 0;
    std::size_t valueCount = 0;
};

} // namespace haylen::animation

namespace haylen::core {

template <> struct EnumNames<haylen::animation::StateGraph::Kind> : EnumTable<haylen::animation::StateGraph::Kind> {
    static constexpr std::array<Entry, 4> kNames{{{"number", Value::Number}, {"boolean", Value::Boolean}, {"trigger", Value::Trigger}, {"vector", Value::Vector}}};
};

} // namespace haylen::core
