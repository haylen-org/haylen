#pragma once

#include <cstdint>
#include <memory>
#include <string_view>

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/ComponentTypeClient.hpp"
#include "haylen/nodes/ComponentTypesClient.hpp"
#include "haylen/nodes/ComponentTypesProvider.hpp"
#include "nodes/NodeObjects.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::nodes {

class NodesPlugin;

// The provider of `haylen.nodes.ComponentTypes`, which adds the component types of plugins to the registry of the nodes plugin. A type leaves once it is removed or its owner ends.
class ComponentTypesService final : public ComponentTypesProvider {
  public:
    explicit ComponentTypesService(NodesPlugin& owner) noexcept : plugin(owner) {}

    // Takes the engine, whose types describe the values of the components and whose kernel turns the owners of the contract into lifetimes, and the objects that lend the nodes of each dimension, once the plugin starts.
    void start(core::Engine& owner, NodeObjects& lender2D, NodeObjects& lender3D) noexcept {
        engine = &owner;
        objects2D = &lender2D;
        objects3D = &lender3D;
    }

    HaylenHandle add(std::string_view name, const ComponentTypesClient::Description& description, ComponentTypeClient component, HaylenOwner owner) override;
    void remove(HaylenHandle component) override;
    void emit(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view event, const core::Variant& value) override;
    void getEvents(std::string_view type, HaylenSink events) override;
    void listTypes(HaylenSink types) override;

  private:
    NodesPlugin& plugin;
    core::Engine* engine = nullptr;
    NodeObjects* objects2D = nullptr;
    NodeObjects* objects3D = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::nodes
