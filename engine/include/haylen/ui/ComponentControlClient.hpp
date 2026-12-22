// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `597950cf79e1500239f89b248bf1a20b402cbe1af781df53f00bbc0bac59f9cf`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/ui/AccessibilityElementsClient.hpp"
#include "haylen/ui/LayerClient.hpp"

namespace haylen::ui {

// The client of the interface `haylen.ui.ComponentControl`, which calls the table of its provider. What makes the nodes of a kind of a plugin a control: the pointers, keys and navigation actions that reach them, the states that pick the styles of their parts and what screen readers read of them. The focus reaches a node of a kind whose description makes it focusable, the screen readers act on it through the focus as a keyboard does, and a press, a hover and the focus set their states by themselves.
class ComponentControlClient final {
  public:
    static constexpr std::string_view kName = "haylen.ui.ComponentControl";

    ComponentControlClient() = default;
    explicit ComponentControlClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiComponentControlTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void handlePointer(HaylenInstance node, const LayerClient::Pointer& event) const {
        const HaylenUiLayerPointer eventValue = LayerClient::Pointer::toC(event);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->handlePointer(self, node, &eventValue, failure.getError());
        failure.check(code, kName, "handlePointer");
    }

    [[nodiscard]] bool handleKey(HaylenInstance node, const LayerClient::Key& event) const {
        const HaylenUiLayerKey eventValue = LayerClient::Key::toC(event);
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->handleKey(self, node, &eventValue, &result, failure.getError());
        failure.check(code, kName, "handleKey");
        return result;
    }

    [[nodiscard]] bool handleAction(HaylenInstance node, const LayerClient::Action& event) const {
        const HaylenUiLayerAction eventValue = LayerClient::Action::toC(event);
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->handleAction(self, node, &eventValue, &result, failure.getError());
        failure.check(code, kName, "handleAction");
        return result;
    }

    [[nodiscard]] std::uint32_t getStates(HaylenInstance node) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getStates(self, node, &result, failure.getError());
        failure.check(code, kName, "getStates");
        return result;
    }

    [[nodiscard]] bool describe(HaylenInstance node, AccessibilityElementsClient elements) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->describe(self, node, elements.getObject(), &result, failure.getError());
        failure.check(code, kName, "describe");
        return result;
    }

  private:
    const HaylenUiComponentControlTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
