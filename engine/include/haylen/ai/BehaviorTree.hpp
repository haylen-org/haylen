#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/ai/BehaviorStatus.hpp"
#include "haylen/ai/Blackboard.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::ai {

// A behavior tree built from a description of composites, decorators and leaves, ticked once per update. Sequences and selectors remember their running child and go on from it on the next tick. Leaves are functions of the blackboard, and actions also take the time step. A node of a kind that the app or a plugin adds is a `Behavior`, which the tree makes for each place of the node and which ticks its children as it needs.
class BehaviorTree final {
  public:
    enum class Kind : std::uint8_t {
        Sequence,
        Selector,
        Parallel,
        Inverter,
        Succeeder,
        Failer,
        Repeater,
        Retry,
        Cooldown,
        Timeout,
        Wait,
        Condition,
        Action,
        Added,
    };

    // The children of a node of an added kind, which its behavior ticks and resets during its own tick.
    class Children final {
      public:
        [[nodiscard]] std::size_t size() const noexcept {
            return indices.size();
        }

        // Each throws `std::out_of_range` for an index past the children.
        BehaviorStatus tick(std::size_t index, float deltaSeconds);
        void reset(std::size_t index);

      private:
        friend class BehaviorTree;

        Children(BehaviorTree& owner, std::span<const std::uint32_t> children) noexcept : tree(owner), indices(children) {}

        [[nodiscard]] std::uint32_t at(std::size_t index) const;

        BehaviorTree& tree;
        std::span<const std::uint32_t> indices;
    };

    // A node of a kind that the app or a plugin adds, which the tree makes for each place of the node.
    class Behavior {
      public:
        Behavior() = default;
        Behavior(const Behavior&) = delete;
        Behavior& operator=(const Behavior&) = delete;
        virtual ~Behavior() = default;

        [[nodiscard]] virtual BehaviorStatus tick(Children& children, Blackboard& blackboard, float deltaSeconds) = 0;
        // Forgets the progress of the node, which runs when the tree or a node above it resets the node.
        virtual void reset() = 0;
    };

    using ActionFunction = std::function<BehaviorStatus(Blackboard&, float)>;
    using ConditionFunction = std::function<bool(Blackboard&)>;
    using BehaviorFactory = std::function<std::unique_ptr<Behavior>()>;

    // A node of a tree description, which the static functions below build.
    struct Node {
        Kind kind = Kind::Sequence;
        std::vector<Node> children{};
        ActionFunction action{};
        ConditionFunction condition{};
        BehaviorFactory behavior{};
        int count = 0;
        float seconds = 0.0F;
    };

    // Runs the children in order and fails as soon as one fails.
    [[nodiscard]] static Node sequence(std::vector<Node> children);
    // Runs the children in order and succeeds as soon as one succeeds.
    [[nodiscard]] static Node selector(std::vector<Node> children);
    // Ticks every unfinished child on each tick, succeeds once `successes` children succeeded and fails once too many failed to reach that.
    [[nodiscard]] static Node parallel(std::vector<Node> children, int successes);
    [[nodiscard]] static Node inverter(Node child);
    // Turns a finished child into a success.
    [[nodiscard]] static Node succeeder(Node child);
    // Turns a finished child into a failure.
    [[nodiscard]] static Node failer(Node child);
    // Runs the child again after each success, once per tick, and succeeds after `count` successes or never with 0. A failure of the child fails it.
    [[nodiscard]] static Node repeater(Node child, int count = 0);
    // Runs the child again after each failure, once per tick, and fails after `count` failures or never with 0. A success of the child succeeds it.
    [[nodiscard]] static Node retry(Node child, int count = 0);
    // Fails without running the child until `seconds` of tree time passed since the child last finished.
    [[nodiscard]] static Node cooldown(Node child, float seconds);
    // Fails and resets the child when it keeps running for more than `seconds`.
    [[nodiscard]] static Node timeout(Node child, float seconds);
    // Runs for `seconds` and then succeeds.
    [[nodiscard]] static Node wait(float seconds);
    [[nodiscard]] static Node condition(ConditionFunction predicate);
    [[nodiscard]] static Node action(ActionFunction function);
    // A node of an added kind, whose factory makes its behavior for each tree that holds it.
    [[nodiscard]] static Node added(BehaviorFactory factory, std::vector<Node> children);

    // Throws `std::invalid_argument` for decorators without exactly one child, leaves without a function, a node of an added kind without a factory or whose factory makes nothing, a parallel node whose success count does not fit its children or a repeater or a retry with a negative count.
    explicit BehaviorTree(Node root);

    // Advances the tree time and ticks the root, which returns to its first child after it finishes. Throws `std::logic_error` when a leaf ticks the tree it runs in.
    BehaviorStatus tick(float deltaSeconds);
    // Forgets the running children, counters and timers, keeping the blackboard. Throws `std::logic_error` when a leaf resets the tree it runs in.
    void reset();

    [[nodiscard]] Blackboard& getBlackboard() noexcept {
        return blackboard;
    }
    [[nodiscard]] BehaviorStatus getStatus() const noexcept {
        return status;
    }
    [[nodiscard]] double getTime() const noexcept {
        return time;
    }
    [[nodiscard]] std::size_t getNodeCount() const noexcept {
        return nodes.size();
    }

  private:
    struct State {
        Kind kind = Kind::Sequence;
        std::vector<std::uint32_t> children{};
        ActionFunction action;
        ConditionFunction condition;
        std::unique_ptr<Behavior> behavior;
        int count = 0;
        float seconds = 0.0F;
        std::size_t current = 0;
        int finished = 0;
        float elapsed = 0.0F;
        double readyAt = 0.0;
        std::vector<BehaviorStatus> results{};
    };

    [[nodiscard]] static Node decorate(Kind kind, Node child, int count, float seconds);
    std::uint32_t compile(Node node);
    BehaviorStatus run(std::uint32_t index, float deltaSeconds);
    BehaviorStatus runParallel(State& node, float deltaSeconds);
    void resetNode(std::uint32_t index);

    std::vector<State> nodes;
    Blackboard blackboard;
    BehaviorStatus status = BehaviorStatus::Success;
    // A double keeps the step of a frame in the sum after days of ticks, where a float stops moving and cooldowns never end.
    double time = 0.0;
    bool ticking = false;
};

} // namespace haylen::ai

namespace haylen::core {

template <> struct EnumNames<haylen::ai::BehaviorTree::Kind> : EnumTable<haylen::ai::BehaviorTree::Kind> {
    static constexpr std::array<Entry, 14> kNames{{
        {"sequence", Value::Sequence},
        {"selector", Value::Selector},
        {"parallel", Value::Parallel},
        {"inverter", Value::Inverter},
        {"succeeder", Value::Succeeder},
        {"failer", Value::Failer},
        {"repeater", Value::Repeater},
        {"retry", Value::Retry},
        {"cooldown", Value::Cooldown},
        {"timeout", Value::Timeout},
        {"wait", Value::Wait},
        {"condition", Value::Condition},
        {"action", Value::Action},
        {"added", Value::Added},
    }};
};

} // namespace haylen::core
