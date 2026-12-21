#pragma once

#include <string_view>

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/ui/AccessibilityProviderClient.hpp"
#include "haylen/ui/AccessibilityProvidersProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ui {

class Ui;

// The provider of `haylen.ui.AccessibilityProviders`, which adds what screen readers read for what plugins draw without nodes to the accessibility providers of the UI. A provider leaves once it is removed or its owner ends.
class AccessibilityProvidersService final : public AccessibilityProvidersProvider {
  public:
    explicit AccessibilityProvidersService(Ui& owner) noexcept : ui(owner) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(std::string_view label, AccessibilityProviderClient provider, HaylenOwner owner) override;
    void remove(HaylenHandle provider) override;

  private:
    Ui& ui;
    core::Engine* engine = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::ui
