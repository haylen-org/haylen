#pragma once

#include <string_view>

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/ui/NavigationEffectClient.hpp"
#include "haylen/ui/NavigationEffectsProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ui {

class Ui;

// The provider of `haylen.ui.NavigationEffects`, which adds the effects of a plugin of any language to the effects of the navigation, the same list that C++ adds to. An effect leaves once it is removed or its owner ends.
class NavigationEffectsService final : public NavigationEffectsProvider {
  public:
    explicit NavigationEffectsService(Ui& owner) noexcept : ui(owner) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, NavigationEffectClient effect, HaylenOwner owner) override;
    void remove(HaylenHandle effect) override;

  private:
    Ui& ui;
    core::Engine* engine = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::ui
