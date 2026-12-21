// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `6b286c31b23b6fdc60dbaccfba41c1b7f1e3667d9cbe3b4dea1089a865378ad8`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/ui/LayerClient.hpp"
#include "haylen/ui/LayersClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.Layers`, whose object fills the table of the contract with the functions of the class.
class LayersProvider {
  public:
    virtual ~LayersProvider() = default;

    LayersProvider(const LayersProvider&) = delete;
    LayersProvider& operator=(const LayersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] LayersClient getClient() noexcept {
        return LayersClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(LayerClient layer, std::int32_t order, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle layer) = 0;

  protected:
    LayersProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenObject layer, int32_t order, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LayersClient::kName, "add", {}}, [&] { *result = static_cast<LayersProvider*>(self)->add(LayerClient(layer), order, owner); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle layer, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LayersClient::kName, "remove", {}}, [&] { static_cast<LayersProvider*>(self)->remove(layer); });
    }

    [[nodiscard]] static const HaylenUiLayersTable& getTable() noexcept {
        static constexpr HaylenUiLayersTable table{.add = &LayersProvider::addEntry, .remove = &LayersProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::ui
