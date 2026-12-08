#include "haylen/ui/layers/LayerStack.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace haylen::ui {

void LayerStack::add(std::shared_ptr<Layer> layer, core::Lifetime lifetime) {
    if (!layer) {
        throw std::invalid_argument("A layer of the UI must not be empty.");
    }

    if (contains(*layer)) {
        throw std::invalid_argument("The layer is in the layer stack of the UI already.");
    }

    const int order = layer->getOrder();
    const auto above = std::ranges::upper_bound(entries, order, {}, &Entry::order);
    entries.insert(above, Entry{.layer = std::move(layer), .lifetime = std::move(lifetime), .order = order, .serial = nextSerial++});
}

bool LayerStack::remove(const Layer& layer) {
    return std::erase_if(entries, [&layer](const Entry& entry) { return entry.layer.get() == &layer; }) > 0;
}

void LayerStack::removeEnded() {
    std::erase_if(entries, [](const Entry& entry) { return entry.lifetime.isEnded(); });
}

Layer* LayerStack::find(std::uint64_t serial) const noexcept {
    const auto found = std::ranges::find(entries, serial, &Entry::serial);
    if (found == entries.end() || found->lifetime.isEnded()) {
        return nullptr;
    }

    return found->layer.get();
}

bool LayerStack::contains(const Layer& layer) const noexcept {
    return std::ranges::any_of(entries, [&layer](const Entry& entry) { return entry.layer.get() == &layer; });
}

void LayerStack::snapshot() {
    walking.clear();
    for (const Entry& entry : entries) {
        if (!entry.lifetime.isEnded()) {
            walking.push_back(entry.layer);
        }
    }
}

void LayerStack::draw(const Layer::DrawContext& context) {
    snapshot();
    for (const std::shared_ptr<Layer>& layer : walking) {
        layer->draw(context);
    }

    walking.clear();
}

bool LayerStack::isAnimating() const {
    return std::ranges::any_of(entries, [](const Entry& entry) { return !entry.lifetime.isEnded() && entry.layer->isAnimating(); });
}

void LayerStack::describeAccessibility(AccessibilityTree& tree, const Context& context) {
    snapshot();
    for (const std::shared_ptr<Layer>& layer : walking) {
        layer->describeAccessibility(tree, context);
    }

    walking.clear();
}

} // namespace haylen::ui
