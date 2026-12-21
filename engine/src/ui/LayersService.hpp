#pragma once

#include <cstdint>
#include <memory>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/SlotMap.hpp"
#include "haylen/ui/LayerClient.hpp"
#include "haylen/ui/LayersProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ui {

class ContractLayer;
class Ui;

// The provider of `haylen.ui.Layers`, which adds the layers of plugins to the layer stack of the UI. A layer leaves once it is removed or its owner ends.
class LayersService final : public LayersProvider {
  public:
    explicit LayersService(Ui& owner) noexcept : ui(owner) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(LayerClient layer, std::int32_t order, HaylenOwner owner) override;
    void remove(HaylenHandle layer) override;

  private:
    Ui& ui;
    core::Engine* engine = nullptr;

    // The stack owns each layer, so a handle reaches only a layer that the stack still holds.
    core::SlotMap<std::weak_ptr<ContractLayer>> added;
};

} // namespace haylen::ui
