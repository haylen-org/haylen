#pragma once

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/PropertyEditorClient.hpp"
#include "haylen/ui/PropertyEditorsClient.hpp"
#include "haylen/ui/PropertyEditorsProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ui {

class Ui;

// The provider of `haylen.ui.PropertyEditors`, which adds the editors of a plugin of any language to the property editors of the UI, the same ones that C++ and scripts add to.
class PropertyEditorsService final : public PropertyEditorsProvider {
  public:
    explicit PropertyEditorsService(Ui& owner) noexcept : ui(owner) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(const PropertyEditorsClient::Match& match, const core::Variant& cell, PropertyEditorClient editor, HaylenOwner owner) override;
    void remove(HaylenHandle editor) override;

  private:
    Ui& ui;
    core::Engine* engine = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::ui
