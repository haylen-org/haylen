// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `784c9738dd99199f917dc3e912dd56abfcf76f48251cb86ce54b052e84e165fb`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/ui/AccessibilityElementsClient.hpp"
#include "haylen/ui/ComponentControlClient.hpp"
#include "haylen/ui/LayerClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.ComponentControl`, whose object fills the table of the contract with the functions of the class.
class ComponentControlProvider {
  public:
    virtual ~ComponentControlProvider() = default;

    ComponentControlProvider(const ComponentControlProvider&) = delete;
    ComponentControlProvider& operator=(const ComponentControlProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ComponentControlClient getClient() noexcept {
        return ComponentControlClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ComponentControlProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ComponentControlProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void handlePointer(HaylenInstance /*node*/, const LayerClient::Pointer& /*event*/) {}
    [[nodiscard]] virtual bool handleKey(HaylenInstance /*node*/, const LayerClient::Key& /*event*/) {
        return false;
    }
    [[nodiscard]] virtual bool handleAction(HaylenInstance /*node*/, const LayerClient::Action& /*event*/) {
        return false;
    }
    [[nodiscard]] virtual std::uint32_t getStates(HaylenInstance /*node*/) {
        return 0;
    }
    [[nodiscard]] virtual bool describe(HaylenInstance /*node*/, AccessibilityElementsClient /*elements*/) {
        return false;
    }

  protected:
    ComponentControlProvider() = default;

  private:
    static HaylenResult handlePointerEntry(void* self, HaylenInstance node, const HaylenUiLayerPointer* event, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentControlClient::kName, "handlePointer", {{event == nullptr ? nullptr : &event->header, HAYLEN_UI_LAYER_POINTER_TYPE, "haylen.ui.Layer.Pointer"}}}, [&] {
            haylen::core::ContractChain::requireKnown(event->header.next, static_cast<ComponentControlProvider*>(self)->getKnownChains(), ComponentControlClient::kName, "handlePointer");
            static_cast<ComponentControlProvider*>(self)->handlePointer(node, LayerClient::Pointer::fromC(*event));
        });
        // clang-format on
    }

    static HaylenResult handleKeyEntry(void* self, HaylenInstance node, const HaylenUiLayerKey* event, bool* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentControlClient::kName, "handleKey", {{event == nullptr ? nullptr : &event->header, HAYLEN_UI_LAYER_KEY_TYPE, "haylen.ui.Layer.Key"}}}, [&] {
            haylen::core::ContractChain::requireKnown(event->header.next, static_cast<ComponentControlProvider*>(self)->getKnownChains(), ComponentControlClient::kName, "handleKey");
            *result = static_cast<ComponentControlProvider*>(self)->handleKey(node, LayerClient::Key::fromC(*event));
        });
        // clang-format on
    }

    static HaylenResult handleActionEntry(void* self, HaylenInstance node, const HaylenUiLayerAction* event, bool* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentControlClient::kName, "handleAction", {{event == nullptr ? nullptr : &event->header, HAYLEN_UI_LAYER_ACTION_TYPE, "haylen.ui.Layer.Action"}}}, [&] {
            haylen::core::ContractChain::requireKnown(event->header.next, static_cast<ComponentControlProvider*>(self)->getKnownChains(), ComponentControlClient::kName, "handleAction");
            *result = static_cast<ComponentControlProvider*>(self)->handleAction(node, LayerClient::Action::fromC(*event));
        });
        // clang-format on
    }

    static HaylenResult getStatesEntry(void* self, HaylenInstance node, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentControlClient::kName, "getStates", {}}, [&] { *result = static_cast<ComponentControlProvider*>(self)->getStates(node); });
    }

    static HaylenResult describeEntry(void* self, HaylenInstance node, HaylenObject elements, bool* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentControlClient::kName, "describe", {}}, [&] {
            haylen::core::ContractArguments::require(elements, ComponentControlClient::kName, "describe", "elements");
            *result = static_cast<ComponentControlProvider*>(self)->describe(node, AccessibilityElementsClient(elements));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenUiComponentControlTable& getTable() noexcept {
        static constexpr HaylenUiComponentControlTable table{.handlePointer = &ComponentControlProvider::handlePointerEntry, .handleKey = &ComponentControlProvider::handleKeyEntry, .handleAction = &ComponentControlProvider::handleActionEntry, .getStates = &ComponentControlProvider::getStatesEntry, .describe = &ComponentControlProvider::describeEntry};
        return table;
    }
};

} // namespace haylen::ui
