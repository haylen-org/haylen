#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/Dimension.hpp"

namespace haylen::nodes {

// The component types that apps find by name, such as from Lua or a saved scene. The nodes plugin holds the registry of the engine, where the types of the engine and the types that apps and plugins add register. An added type answers its name before the type of the engine that has the same one, which its full name of `core::BuiltInName` still finds.
class ComponentTypes final {
  public:
    // Makes the pool of a component type from the pool that holds the values of its components, such as one that also draws them.
    using PoolMaker = std::function<std::unique_ptr<ComponentPool>(std::unique_ptr<ComponentPool> values)>;

    // Registers a type of the engine. Throws `std::invalid_argument` for a type without a name or with the name of a registered type of the engine, and for an event of it without a name or named twice.
    void add(std::shared_ptr<const ComponentType> type);

    // Registers a type of an app or a plugin, as `NodesPlugin::addComponentType` does. Throws as `add` does, for the name of another added type.
    void addExtension(std::shared_ptr<const ComponentType> type);

    // Takes the type out of the registry, or does nothing for a type it lacks. The trees keep their components of it until they remove them.
    void remove(const ComponentType& type);

    // Returns the type with the name, an added one before the one of the engine, or null. A full name finds the type of the engine alone.
    [[nodiscard]] std::shared_ptr<const ComponentType> find(std::string_view name) const;

    [[nodiscard]] const std::vector<std::shared_ptr<const ComponentType>>& getTypes() const noexcept {
        return types;
    }

    // Has a maker finish the pools of the component types that plugins add through the contract to a group, such as `drawable2d`, whose own pools only hold the values of their components. The maker takes the pools that trees of the dimension make from now on, in the place of the one before it.
    void setPoolMaker(std::string group, Dimension dimension, PoolMaker maker);

    // Returns the pool that the maker of the group makes from the pool of the values, or that pool itself for a group without a maker in the dimension.
    [[nodiscard]] std::unique_ptr<ComponentPool> finishPool(std::string_view group, Dimension dimension, std::unique_ptr<ComponentPool> values) const;

  private:
    using Types = std::vector<std::shared_ptr<const ComponentType>>;

    static void check(const std::shared_ptr<const ComponentType>& type, const Types& others);
    [[nodiscard]] static Types::const_iterator findNamed(const Types& held, std::string_view name) noexcept;
    void tellCovered(std::string_view name) const;

    // Every type, and those of them that apps and plugins added.
    Types types;
    Types extensions;
    Types ofEngine;
    std::map<std::pair<std::string, Dimension>, PoolMaker> poolMakers;
};

} // namespace haylen::nodes
