#include "haylen/ui/layers/LayerStack.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/Panes.hpp"
#include "ui/native/NativeViewCompositor.hpp"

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
            walking.push_back(entry);
        }
    }
}

// A layer over the GUIs covers the native views of the GUIs where it paints, so the views leave that part to it and the content shows over them.
void LayerStack::draw(Context& context, graphics2d::Renderer2D& renderer, const Layer& guis) {
    snapshot();
    Backend& backend = context.getBackend();
    bool overGuis = false;
    for (const Entry& entry : walking) {
        if (find(entry.serial) == nullptr) {
            continue;
        }

        DrawList& list = context.getFrameDrawList();
        entry.layer->draw({.list = list});
        if (!list.empty()) {
            context.beginPane({.id = Panes::makeId("layer", entry.serial), .area = backend.getDisplayRect(), .input = false, .group = entry.layer.get()});
            context.play(list);
            context.endPane();
        }

        NativeViewCompositor* views = context.getNativeViews();
        if (overGuis && views != nullptr && !list.empty()) {
            views->noteLayer(list.getBounds());
        }

        if (entry.layer.get() == &guis) {
            backend.render(renderer);
            overGuis = true;
        } else {
            backend.renderPanes(renderer, entry.layer.get());
        }
    }

    walking.clear();
}

bool LayerStack::isAnimating() const {
    return std::ranges::any_of(entries, [](const Entry& entry) { return !entry.lifetime.isEnded() && entry.layer->isAnimating(); });
}

void LayerStack::describeAccessibility(AccessibilityTree& tree, const Context& context) {
    snapshot();
    for (const Entry& entry : walking) {
        if (find(entry.serial) != nullptr) {
            entry.layer->describeAccessibility(tree, context);
        }
    }

    walking.clear();
}

} // namespace haylen::ui
