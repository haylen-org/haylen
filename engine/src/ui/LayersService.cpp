#include "ui/LayersService.hpp"

#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/ui/Ui.hpp"
#include "ui/ContractLayer.hpp"

namespace haylen::ui {

HaylenHandle LayersService::add(LayerClient layer, std::int32_t order, HaylenOwner owner) {
    if (!layer.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A layer of the UI needs the object that draws it and hears its input.");
    }

    // The handles of layers whose owners ended leave with the next layer that comes.
    added.removeIf([](const std::weak_ptr<ContractLayer>& entry) { return entry.expired(); });

    auto contractLayer = std::make_shared<ContractLayer>(layer, order, ui.getContext());
    ui.addLayer(contractLayer, engine->getKernel().getLifetimes().toLifetime(owner));

    return added.add(contractLayer);
}

void LayersService::remove(HaylenHandle layer) {
    const std::optional<std::weak_ptr<ContractLayer>> removed = added.remove(layer);
    const std::shared_ptr<ContractLayer> held = removed ? removed->lock() : nullptr;
    if (held == nullptr || !ui.removeLayer(*held)) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The layer {} of the UI left already, since it was removed or its owner ended.", layer));
    }
}

} // namespace haylen::ui
