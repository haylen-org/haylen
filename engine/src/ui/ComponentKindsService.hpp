#pragma once

#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/ComponentKindClient.hpp"
#include "haylen/ui/ComponentKindsClient.hpp"
#include "haylen/ui/ComponentKindsProvider.hpp"
#include "ui/ContractComponent.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ui {

class Ui;

// The provider of `haylen.ui.ComponentKinds`, which adds the kinds of nodes of plugins to the component kinds of the UI, a kind that replaces a built-in kind among them. A kind leaves once it is removed or its owner ends.
class ComponentKindsService final : public ComponentKindsProvider {
  public:
    explicit ComponentKindsService(Ui& owner) noexcept : ui(owner) {}

    // Takes the engine, whose types describe the objects of the nodes and whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    HaylenHandle add(std::string_view kind, const ComponentKindsClient::Description& description, ComponentKindClient component, HaylenOwner owner) override;
    void remove(HaylenHandle component) override;
    void emit(HaylenInstance node, std::string_view event, const core::Variant& value) override;
    void listKinds(HaylenSink kinds) override;

  private:
    [[nodiscard]] static std::vector<std::string> toNames(std::span<const HaylenString> texts);

    Ui& ui;
    core::Engine* engine = nullptr;
    core::ConnectionHandles handles;

    // The nodes of the kinds by their objects, which each node leaves as it goes, also after the service.
    std::shared_ptr<ContractComponent::Nodes> nodes = std::make_shared<ContractComponent::Nodes>();
};

} // namespace haylen::ui
