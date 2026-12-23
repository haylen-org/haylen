#include "haylen/3d/nodes/BehaviorCall3D.hpp"

#include <utility>

namespace haylen::nodes3d {

const BehaviorValue3D& BehaviorCall3D::getInput(std::size_t index) {
    const BehaviorGraph3D::Input& input = player.graph->getInputs()[node.firstInput + index];
    if (input.node != BehaviorGraph3D::kNone && player.isStale(input.node)) {
        player.evaluate(input.node);
    }

    return player.values[input.value];
}

void BehaviorCall3D::readInputs() {
    for (std::size_t index = 0; index < node.inputCount; ++index) {
        static_cast<void>(getInput(index));
    }
}

// The nodes that the inputs read collect values too, so every input is up to date before the first one joins the list.
std::span<const BehaviorValue3D> BehaviorCall3D::collectInputs(std::size_t first, std::size_t count) {
    readInputs();
    player.collected.clear();
    for (std::size_t index = 0; index < count; ++index) {
        player.collected.push_back(getInput(first + index));
    }

    return player.collected;
}

void BehaviorCall3D::setOutput(std::size_t index, const BehaviorValue3D& value) {
    player.values[node.firstOutput + index] = value;
}

const BehaviorValue3D& BehaviorCall3D::getOutput(std::size_t index) const {
    return player.values[node.firstOutput + index];
}

void BehaviorCall3D::follow(std::size_t flow) {
    const BehaviorGraph3D::Flow target = getFlow(flow);
    if (target.node != BehaviorGraph3D::kNone) {
        player.steps.push_back({.node = target.node, .entry = target.entry});
    }
}

void BehaviorCall3D::resume(std::uint32_t step) {
    player.steps.push_back({.node = place, .step = step});
}

BehaviorGraph3D::Flow BehaviorCall3D::getFlow(std::size_t flow) const {
    return player.graph->getFlows()[node.firstFlow + flow];
}

std::int64_t& BehaviorCall3D::getState(std::size_t index) {
    return player.state[node.firstState + index];
}

// The state holds the place of what the node found among the pointers that the player found, plus 1. A property of the graph itself, such as a delay, comes and goes, so it is found every time.
std::optional<BehaviorTarget3D::Property> BehaviorCall3D::findProperty(const BehaviorPointer3D& pointer, std::size_t firstInput, std::size_t slot) {
    if (!pointer.write(collectInputs(firstInput, pointer.getParameters().size()), player.pointerText)) {
        return std::nullopt;
    }

    std::int64_t& state = getState(slot);
    if (state != 0) {
        const BehaviorPlayer3D::Found& found = player.found[static_cast<std::size_t>(state - 1)];
        if (found.pointer == player.pointerText) {
            return found.property;
        }
    }

    if (const std::optional<BehaviorTarget3D::Property> own = player.findOwnProperty(player.pointerText)) {
        return own;
    }

    const std::optional<BehaviorTarget3D::Property> property = player.target.findProperty(player.pointerText);
    if (!property) {
        return std::nullopt;
    }

    if (state == 0) {
        player.found.emplace_back();
        state = static_cast<std::int64_t>(player.found.size());
    }

    BehaviorPlayer3D::Found& found = player.found[static_cast<std::size_t>(state - 1)];
    found.pointer = player.pointerText;
    found.property = *property;
    return property;
}

} // namespace haylen::nodes3d
