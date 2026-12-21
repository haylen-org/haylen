// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `96448d123286bdc7319d9ad694adbde6723ccf79126e14cb1c79fb1fa6b78206`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/ui/LayerClient.hpp"

namespace haylen::ui {

// The client of the service `haylen.ui.Layers`, which calls the table of its provider. The layers that plugins add to the layer stack of the UI.
class LayersClient final {
  public:
    static constexpr std::string_view kName = "haylen.ui.Layers";

    LayersClient() = default;
    explicit LayersClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiLayersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(LayerClient layer, std::int32_t order, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, layer.getObject(), order, owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle layer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, layer, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenUiLayersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
