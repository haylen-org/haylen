#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "haylen/core/Lifetime.hpp"
#include "haylen/ui/layers/Layer.hpp"

namespace haylen::graphics2d {
class Renderer2D;
}

namespace haylen::ui {

class Context;

// Orders what draws and what takes input in the UI: the layers that plugins add under the GUIs of the app, the GUIs of the app, the layers that plugins add over them and the debug tools on top. The stack draws from the bottom and the input router hands input from the top.
class LayerStack final {
  public:
    // A layer in the stack, with the owner whose end removes it and a number that no other layer of the stack ever takes, which tells a layer from one added later at the same address.
    struct Entry {
        std::shared_ptr<Layer> layer;
        core::Lifetime lifetime{};
        int order = 0;
        std::uint64_t serial = 0;
    };

    // Adds a layer above the layers of a lower order and those of the same order added before it, until its owner ends or it is removed. Throws `std::invalid_argument` for a missing layer or a layer the stack holds already.
    void add(std::shared_ptr<Layer> layer, core::Lifetime lifetime = {});
    bool remove(const Layer& layer);

    // Removes the layers whose owner ended.
    void removeEnded();
    void clear() noexcept {
        entries.clear();
    }

    // The layers from the bottom to the top.
    [[nodiscard]] std::span<const Entry> getLayers() const noexcept {
        return entries;
    }

    // Returns the layer of a serial, or null once it left the stack.
    [[nodiscard]] Layer* find(std::uint64_t serial) const noexcept;
    [[nodiscard]] bool contains(const Layer& layer) const noexcept;

    // Draws every layer whose owner lives, from the bottom, each in a pane of its own that its group of panes draws with, such as the windows of the debug layer, while the GUIs of the app draw in the turn of their layer.
    void draw(Context& context, graphics2d::Renderer2D& renderer, const Layer& guis);
    [[nodiscard]] bool isAnimating() const;
    void describeAccessibility(AccessibilityTree& tree, const Context& context);

  private:
    // Copies the layers whose owner lives into storage that the next copy reuses, since a layer may add or remove layers while it draws.
    void snapshot();

    std::vector<Entry> entries;
    std::vector<Entry> walking;
    std::uint64_t nextSerial = 1;
};

} // namespace haylen::ui
