#include "haylen/ai/BehaviorTree.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <stdexcept>
#include <utility>

namespace haylen::ai {

BehaviorTree::Node BehaviorTree::sequence(std::vector<Node> children) {
    return {.kind = Kind::Sequence, .children = std::move(children)};
}

BehaviorTree::Node BehaviorTree::selector(std::vector<Node> children) {
    return {.kind = Kind::Selector, .children = std::move(children)};
}

BehaviorTree::Node BehaviorTree::parallel(std::vector<Node> children, int successes) {
    return {.kind = Kind::Parallel, .children = std::move(children), .count = successes};
}

BehaviorTree::Node BehaviorTree::decorate(Kind kind, Node child, int count, float seconds) {
    Node node{.kind = kind, .count = count, .seconds = seconds};
    node.children.push_back(std::move(child));
    return node;
}

BehaviorTree::Node BehaviorTree::inverter(Node child) {
    return decorate(Kind::Inverter, std::move(child), 0, 0.0F);
}

BehaviorTree::Node BehaviorTree::succeeder(Node child) {
    return decorate(Kind::Succeeder, std::move(child), 0, 0.0F);
}

BehaviorTree::Node BehaviorTree::failer(Node child) {
    return decorate(Kind::Failer, std::move(child), 0, 0.0F);
}

BehaviorTree::Node BehaviorTree::repeater(Node child, int count) {
    return decorate(Kind::Repeater, std::move(child), count, 0.0F);
}

BehaviorTree::Node BehaviorTree::retry(Node child, int count) {
    return decorate(Kind::Retry, std::move(child), count, 0.0F);
}

BehaviorTree::Node BehaviorTree::cooldown(Node child, float seconds) {
    return decorate(Kind::Cooldown, std::move(child), 0, seconds);
}

BehaviorTree::Node BehaviorTree::timeout(Node child, float seconds) {
    return decorate(Kind::Timeout, std::move(child), 0, seconds);
}

BehaviorTree::Node BehaviorTree::wait(float seconds) {
    return {.kind = Kind::Wait, .seconds = seconds};
}

BehaviorTree::Node BehaviorTree::condition(ConditionFunction predicate) {
    return {.kind = Kind::Condition, .condition = std::move(predicate)};
}

BehaviorTree::Node BehaviorTree::action(ActionFunction function) {
    return {.kind = Kind::Action, .action = std::move(function)};
}

BehaviorTree::Node BehaviorTree::added(BehaviorFactory factory, std::vector<Node> children) {
    return {.kind = Kind::Added, .children = std::move(children), .behavior = std::move(factory)};
}

std::uint32_t BehaviorTree::Children::at(std::size_t index) const {
    if (index >= indices.size()) {
        throw std::out_of_range(std::format("The node of a behavior tree asked for its child {}, while it has {} children.", index, indices.size()));
    }

    return indices[index];
}

BehaviorStatus BehaviorTree::Children::tick(std::size_t index, float deltaSeconds) {
    return tree.run(at(index), deltaSeconds);
}

void BehaviorTree::Children::reset(std::size_t index) {
    tree.resetNode(at(index));
}

BehaviorTree::BehaviorTree(Node root) {
    compile(std::move(root));
}

// Nodes are stored depth first, so the root comes first and every child after its parent.
std::uint32_t BehaviorTree::compile(Node node) {
    const bool decorator = node.kind != Kind::Sequence && node.kind != Kind::Selector && node.kind != Kind::Parallel && node.kind != Kind::Wait && node.kind != Kind::Condition && node.kind != Kind::Action && node.kind != Kind::Added;
    if (decorator && node.children.size() != 1) {
        throw std::invalid_argument("A behavior tree decorator needs exactly one child.");
    }

    if ((node.kind == Kind::Condition && !node.condition) || (node.kind == Kind::Action && !node.action)) {
        throw std::invalid_argument("A behavior tree leaf needs a function.");
    }

    if (node.kind == Kind::Parallel && (node.count < 1 || static_cast<std::size_t>(node.count) > node.children.size())) {
        throw std::invalid_argument("A parallel node needs between one success and as many successes as it has children.");
    }

    if ((node.kind == Kind::Repeater || node.kind == Kind::Retry) && node.count < 0) {
        throw std::invalid_argument("A repeater or a retry needs a count of 0 or more, where 0 repeats it without end.");
    }

    std::unique_ptr<Behavior> behavior;
    if (node.kind == Kind::Added) {
        if (!node.behavior) {
            throw std::invalid_argument("A behavior tree node of an added kind needs a factory of its behavior.");
        }

        behavior = node.behavior();
        if (!behavior) {
            throw std::invalid_argument("The factory of a behavior tree node of an added kind made no behavior.");
        }
    }

    const auto index = static_cast<std::uint32_t>(nodes.size());
    nodes.push_back({.kind = node.kind, .action = std::move(node.action), .condition = std::move(node.condition), .behavior = std::move(behavior), .count = node.count, .seconds = node.seconds});
    std::vector<std::uint32_t> children;
    for (Node& child : node.children) {
        children.push_back(compile(std::move(child)));
    }

    nodes[index].children = std::move(children);
    return index;
}

BehaviorStatus BehaviorTree::tick(float deltaSeconds) {
    if (ticking) {
        throw std::logic_error("The behavior tree is already ticking.");
    }

    // A leaf that fails ends the tick all the same, so the tree ticks again afterwards.
    struct TickScope {
        bool& active;
        ~TickScope() {
            active = false;
        }
    } scope{ticking};
    ticking = true;
    time += deltaSeconds;
    status = run(0, deltaSeconds);
    return status;
}

// The nodes that run during a tick hold their progress, so a reset waits until the tick returned.
void BehaviorTree::reset() {
    if (ticking) {
        throw std::logic_error("The behavior tree cannot reset while it ticks. Call \"reset\" after \"tick\" returns.");
    }

    for (std::uint32_t index = 0; index < nodes.size(); ++index) {
        resetNode(index);
        nodes[index].readyAt = 0.0;
    }

    status = BehaviorStatus::Success;
}

void BehaviorTree::resetNode(std::uint32_t index) {
    State& node = nodes[index];
    node.current = 0;
    node.finished = 0;
    node.elapsed = 0.0;
    node.results.clear();
    if (node.behavior) {
        node.behavior->reset();
    }

    for (const std::uint32_t child : node.children) {
        resetNode(child);
    }
}

BehaviorStatus BehaviorTree::runParallel(State& node, float deltaSeconds) {
    if (node.results.size() != node.children.size()) {
        node.results.assign(node.children.size(), BehaviorStatus::Running);
    }

    int successes = 0;
    int failures = 0;
    for (std::size_t child = 0; child < node.children.size(); ++child) {
        if (node.results[child] == BehaviorStatus::Running) {
            node.results[child] = run(node.children[child], deltaSeconds);
        }

        successes += node.results[child] == BehaviorStatus::Success ? 1 : 0;
        failures += node.results[child] == BehaviorStatus::Failure ? 1 : 0;
    }

    const bool succeeded = successes >= node.count;
    if (!succeeded && failures <= static_cast<int>(node.children.size()) - node.count) {
        return BehaviorStatus::Running;
    }

    for (const std::uint32_t child : node.children) {
        resetNode(child);
    }

    node.results.clear();
    return succeeded ? BehaviorStatus::Success : BehaviorStatus::Failure;
}

BehaviorStatus BehaviorTree::run(std::uint32_t index, float deltaSeconds) {
    State& node = nodes[index];
    switch (node.kind) {
    case Kind::Sequence:
    case Kind::Selector: {
        const BehaviorStatus stop = node.kind == Kind::Sequence ? BehaviorStatus::Failure : BehaviorStatus::Success;
        while (node.current < node.children.size()) {
            const BehaviorStatus result = run(node.children[node.current], deltaSeconds);
            if (result == BehaviorStatus::Running) {
                return result;
            }

            if (result == stop) {
                node.current = 0;
                return stop;
            }

            ++node.current;
        }

        node.current = 0;
        return stop == BehaviorStatus::Failure ? BehaviorStatus::Success : BehaviorStatus::Failure;
    }
    case Kind::Parallel:
        return runParallel(node, deltaSeconds);
    case Kind::Inverter: {
        const BehaviorStatus result = run(node.children.front(), deltaSeconds);
        return result == BehaviorStatus::Running ? result : (result == BehaviorStatus::Success ? BehaviorStatus::Failure : BehaviorStatus::Success);
    }
    case Kind::Succeeder:
    case Kind::Failer: {
        const BehaviorStatus result = run(node.children.front(), deltaSeconds);
        return result == BehaviorStatus::Running ? result : (node.kind == Kind::Succeeder ? BehaviorStatus::Success : BehaviorStatus::Failure);
    }
    case Kind::Repeater:
    case Kind::Retry: {
        // A repeater goes on after successes and a retry goes on after failures, until the count runs out.
        const BehaviorStatus result = run(node.children.front(), deltaSeconds);
        const BehaviorStatus goesOn = node.kind == Kind::Repeater ? BehaviorStatus::Success : BehaviorStatus::Failure;

        if (result == BehaviorStatus::Running) {
            return result;
        }

        if (result != goesOn) {
            node.finished = 0;
            return result;
        }

        if (node.count > 0 && ++node.finished >= node.count) {
            node.finished = 0;
            return result;
        }

        return BehaviorStatus::Running;
    }
    case Kind::Cooldown: {
        if (time < node.readyAt) {
            return BehaviorStatus::Failure;
        }

        const BehaviorStatus result = run(node.children.front(), deltaSeconds);
        if (result != BehaviorStatus::Running) {
            node.readyAt = time + node.seconds;
        }

        return result;
    }
    case Kind::Timeout: {
        node.elapsed += static_cast<double>(deltaSeconds);
        const BehaviorStatus result = run(node.children.front(), deltaSeconds);
        if (result != BehaviorStatus::Running) {
            node.elapsed = 0.0;
            return result;
        }

        if (node.elapsed > node.seconds) {
            resetNode(index);
            return BehaviorStatus::Failure;
        }

        return result;
    }
    case Kind::Wait:
        node.elapsed += static_cast<double>(deltaSeconds);
        if (node.elapsed >= node.seconds) {
            node.elapsed = 0.0;
            return BehaviorStatus::Success;
        }

        return BehaviorStatus::Running;
    case Kind::Condition:
        return node.condition(blackboard) ? BehaviorStatus::Success : BehaviorStatus::Failure;
    case Kind::Added: {
        Children children(*this, node.children);
        return node.behavior->tick(children, blackboard, deltaSeconds);
    }
    case Kind::Action:
        break;
    }
    return node.action(blackboard, deltaSeconds);
}

} // namespace haylen::ai
