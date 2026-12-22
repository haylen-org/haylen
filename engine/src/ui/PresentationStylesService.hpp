#pragma once

#include <string_view>

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/ui/PresentationStyleClient.hpp"
#include "haylen/ui/PresentationStylesProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ui {

class Ui;

// The provider of `haylen.ui.PresentationStyles`, which adds the styles of a plugin of any language to the styles of the presentations, the same list that C++ adds to. It reads the traits of a style as it adds it, and a style leaves once it is removed or its owner ends.
class PresentationStylesService final : public PresentationStylesProvider {
  public:
    explicit PresentationStylesService(Ui& owner) noexcept : ui(owner) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, PresentationStyleClient style, HaylenOwner owner) override;
    void remove(HaylenHandle style) override;

  private:
    Ui& ui;
    core::Engine* engine = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::ui
