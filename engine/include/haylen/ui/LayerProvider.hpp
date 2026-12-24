// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `82d03ae0dcfc316d85ebe060e9b4962fe04c05685fe5c8aae1eb95f5726538f6`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/LayerClient.hpp"
#include "haylen/ui/PainterClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.Layer`, whose object fills the table of the contract with the functions of the class.
class LayerProvider {
  public:
    virtual ~LayerProvider() = default;

    LayerProvider(const LayerProvider&) = delete;
    LayerProvider& operator=(const LayerProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] LayerClient getClient() noexcept {
        return LayerClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static LayerProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<LayerProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool hitTest(haylen::math::Vec2 /*point*/) noexcept {
        return false;
    }
    [[nodiscard]] virtual bool handlePointer(const LayerClient::Pointer& /*event*/) {
        return false;
    }
    [[nodiscard]] virtual bool handleKey(const LayerClient::Key& /*event*/) {
        return false;
    }
    [[nodiscard]] virtual bool handleAction(const LayerClient::Action& /*event*/) {
        return false;
    }
    virtual void draw(PainterClient painter) = 0;
    [[nodiscard]] virtual bool isAnimating() noexcept {
        return false;
    }

  protected:
    LayerProvider() = default;

  private:
    static bool hitTestEntry(void* self, HaylenVec2 point) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, LayerClient::kName, "hitTest", {}}, [&]() noexcept { return static_cast<LayerProvider*>(self)->hitTest(haylen::core::ContractValues::fromC(point)); });
    }

    static HaylenResult handlePointerEntry(void* self, const HaylenUiLayerPointer* event, bool* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LayerClient::kName, "handlePointer", {{event == nullptr ? nullptr : &event->header, HAYLEN_UI_LAYER_POINTER_TYPE, "haylen.ui.Layer.Pointer"}}}, [&] {
            haylen::core::ContractChain::requireKnown(event->header.next, static_cast<LayerProvider*>(self)->getKnownChains(), LayerClient::kName, "handlePointer");
            *result = static_cast<LayerProvider*>(self)->handlePointer(LayerClient::Pointer::fromC(*event));
        });
        // clang-format on
    }

    static HaylenResult handleKeyEntry(void* self, const HaylenUiLayerKey* event, bool* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LayerClient::kName, "handleKey", {{event == nullptr ? nullptr : &event->header, HAYLEN_UI_LAYER_KEY_TYPE, "haylen.ui.Layer.Key"}}}, [&] {
            haylen::core::ContractChain::requireKnown(event->header.next, static_cast<LayerProvider*>(self)->getKnownChains(), LayerClient::kName, "handleKey");
            *result = static_cast<LayerProvider*>(self)->handleKey(LayerClient::Key::fromC(*event));
        });
        // clang-format on
    }

    static HaylenResult handleActionEntry(void* self, const HaylenUiLayerAction* event, bool* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LayerClient::kName, "handleAction", {{event == nullptr ? nullptr : &event->header, HAYLEN_UI_LAYER_ACTION_TYPE, "haylen.ui.Layer.Action"}}}, [&] {
            haylen::core::ContractChain::requireKnown(event->header.next, static_cast<LayerProvider*>(self)->getKnownChains(), LayerClient::kName, "handleAction");
            *result = static_cast<LayerProvider*>(self)->handleAction(LayerClient::Action::fromC(*event));
        });
        // clang-format on
    }

    static HaylenResult drawEntry(void* self, HaylenObject painter, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LayerClient::kName, "draw", {}}, [&] {
            haylen::core::ContractArguments::require(painter, LayerClient::kName, "draw", "painter");
            static_cast<LayerProvider*>(self)->draw(PainterClient(painter));
        });
        // clang-format on
    }

    static bool isAnimatingEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, LayerClient::kName, "isAnimating", {}}, [&]() noexcept { return static_cast<LayerProvider*>(self)->isAnimating(); });
    }

    [[nodiscard]] static const HaylenUiLayerTable& getTable() noexcept {
        static constexpr HaylenUiLayerTable table{.hitTest = &LayerProvider::hitTestEntry, .handlePointer = &LayerProvider::handlePointerEntry, .handleKey = &LayerProvider::handleKeyEntry, .handleAction = &LayerProvider::handleActionEntry, .draw = &LayerProvider::drawEntry, .isAnimating = &LayerProvider::isAnimatingEntry};
        return table;
    }
};

} // namespace haylen::ui
