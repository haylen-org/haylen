#include "3d/animation/ScriptNodes3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <stdexcept>
#include <utility>

#include "3d/animation/AnimatorComponent3D.hpp"

namespace haylen::animation3d {

ScriptNodes3D::Entry::Entry(const Animator3D& target, std::string label, ScriptNode3D value, core::Lifetime lifetime) : animator(target), name(std::move(label)), node(std::move(value)), weights(node.inputs.size(), 1.0F / static_cast<float>(node.inputs.size())), owner(std::move(lifetime)) {}

// The function goes at once unless it runs, so what it holds, such as a Lua function, leaves with the connection.
void ScriptNodes3D::Entry::disconnect() {
    connected = false;
    if (!running) {
        node.evaluate = {};
    }
}

bool ScriptNodes3D::Entry::isConnected() const noexcept {
    return connected && !owner.isEnded();
}

void ScriptNodes3D::Entry::setBlocked(bool value) {
    blocked = value;
}

bool ScriptNodes3D::Entry::isBlocked() const noexcept {
    return blocked;
}

core::Connection ScriptNodes3D::add(const Animator3D& animator, std::string name, ScriptNode3D node, core::Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("A script node of an animator needs a name.");
    }

    if (node.inputs.empty()) {
        throw std::invalid_argument(std::format("The script node \"{}\" needs at least one input, the name of a layer of its animator.", name));
    }

    if (!node.evaluate) {
        throw std::invalid_argument(std::format("The script node \"{}\" needs a function that writes its weights.", name));
    }

    const std::vector<AnimatorComponent3D::Layer>& layers = AnimatorComponent3D::find(animator.getComponent()).animator.layers;
    for (const std::string& input : node.inputs) {
        const auto layer = std::ranges::find(layers, input, &AnimatorComponent3D::Layer::name);
        if (layer == layers.end()) {
            throw std::invalid_argument(std::format("The script node \"{}\" weighs the layer \"{}\", which its animator lacks. Add the layer before the node.", name, input));
        }

        if (layer->settings.mode != animation::LayerMode::Override) {
            throw std::invalid_argument(std::format("The script node \"{}\" blends the layer \"{}\", which adds to the pose. A script node blends only layers that override it.", name, input));
        }

        if (std::ranges::count(node.inputs, input) > 1) {
            throw std::invalid_argument(std::format("The script node \"{}\" names the layer \"{}\" twice.", name, input));
        }
    }

    auto entry = std::make_shared<Entry>(animator, std::move(name), std::move(node), std::move(owner));
    entries.push_back(entry);
    return core::Connection(std::weak_ptr<core::Connection::Link>(entry));
}

void ScriptNodes3D::weigh(float deltaSeconds) {
    std::erase_if(entries, [](const std::shared_ptr<Entry>& entry) { return !entry->isConnected() || !entry->animator.isValid(); });
    running.assign(entries.begin(), entries.end());
    for (const std::shared_ptr<Entry>& entry : running) {
        if (entry->isConnected() && !entry->blocked && entry->animator.isValid()) {
            weigh(*entry, deltaSeconds);
        }
    }

    running.clear();
}

void ScriptNodes3D::clear() noexcept {
    entries.clear();
}

void ScriptNodes3D::weigh(Entry& entry, float deltaSeconds) {
    entry.running = true;
    try {
        entry.node.evaluate(deltaSeconds, entry.weights);
    } catch (...) {
        entry.running = false;
        throw;
    }

    entry.running = false;
    if (!entry.connected) {
        entry.node.evaluate = {};
        return;
    }

    // The function may end its own owner or the animator, which then takes no weights.
    if (entry.isConnected() && entry.animator.isValid()) {
        apply(entry);
    }
}

// The layers override the pose one after another, so each input takes its weight over the sum of its own and those of the inputs before it in the order of the layers, and the inputs blend by their shares: weights of 1 and 3 give a quarter and three quarters, whatever the pose below them.
void ScriptNodes3D::apply(Entry& entry) {
    float sum = 0.0F;
    for (const float weight : entry.weights) {
        if (!std::isfinite(weight) || weight < 0.0F) {
            throw std::invalid_argument(std::format("The script node \"{}\" wrote the weight {}, which is not a finite number of 0 or more.", entry.name, weight));
        }

        sum += weight;
    }

    if (sum <= 0.0F) {
        throw std::invalid_argument(std::format("The script node \"{}\" wrote weights that are all 0. Give at least one input a weight above 0.", entry.name));
    }

    float below = 0.0F;
    std::size_t found = 0;
    for (AnimatorComponent3D::Layer& layer : AnimatorComponent3D::find(entry.animator.getComponent()).animator.layers) {
        const auto input = std::ranges::find(entry.node.inputs, layer.name);
        if (input == entry.node.inputs.end()) {
            continue;
        }

        const float weight = entry.weights[static_cast<std::size_t>(input - entry.node.inputs.begin())];
        below += weight;
        layer.settings.weight = below > 0.0F ? weight / below : 0.0F;
        layer.target = layer.settings.weight;
        layer.rate = 0.0F;
        ++found;
    }

    if (found != entry.node.inputs.size()) {
        throw std::invalid_argument(std::format("The script node \"{}\" weighs a layer that its animator no longer holds. Remove the node with its connection before its layers.", entry.name));
    }
}

} // namespace haylen::animation3d
