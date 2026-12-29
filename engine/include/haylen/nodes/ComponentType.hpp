#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/nodes/ComponentEvents.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/Phase.hpp"

namespace haylen::nodes {

class Component;
class ComponentPool;
class NodeTree;

// A kind of component that nodes hold, such as a sprite, a body or an agent. A type names the dimensions whose nodes take it and the phases of the frame it runs in, describes the values of one component through the type registry, and makes for every tree the pool that keeps the components of that tree in arrays, so one call runs every component of the type in a phase. Built-in types and the types of plugins register alike, in the `ComponentTypes` of the nodes plugin.
class ComponentType {
  public:
    // An asset that a component loads as it joins a node: its path or its reference, the type of asset, or an empty one for the type that loads its extension, and the options of the load.
    struct Asset {
        std::string path{};
        std::string type{};
        core::Json options = core::Json::object();
    };

    // Takes the type of the values of one component in the type registry of the engine, which outlives the component type.
    explicit ComponentType(const core::TypeDescriptor& valueType) noexcept : values(valueType) {}
    virtual ~ComponentType() = default;

    ComponentType(const ComponentType&) = delete;
    ComponentType& operator=(const ComponentType&) = delete;

    // The name that apps find the type by, with the dimension of a type of one dimension, such as `sprite2d`.
    [[nodiscard]] virtual std::string_view getName() const noexcept = 0;

    // The name that saved components, prefabs and scripts write for the type, which is its name, or the full one of `core::BuiltInName` while an added type answers the name of a type of the engine.
    [[nodiscard]] std::string getKey() const;

    // Whether the engine registered the type, and no app or plugin.
    [[nodiscard]] bool isBuiltIn() const noexcept {
        return builtIn;
    }

    // Returns the options that an object of components by the names of their types holds for this type, or its end.
    [[nodiscard]] core::Json::const_iterator findIn(const core::Json& components) const;
    [[nodiscard]] virtual std::span<const Dimension> getDimensions() const noexcept = 0;
    [[nodiscard]] virtual std::span<const Phase> getPhases() const noexcept = 0;

    // The group of the type, such as `drawable2d` for what a 2D node shows, of which a node holds at most one component, or empty for a type of no group.
    [[nodiscard]] virtual std::string_view getGroup() const noexcept {
        return {};
    }

    // The type of the values of one component in the type registry. Its properties marked `serialize` are the options of a component, which saving writes, and every property is what `Component::get` and `Component::set` read and write.
    [[nodiscard]] const core::TypeDescriptor& getValues() const noexcept {
        return values;
    }

    // Returns the assets that a component with the options loads as it joins a node, which a build over frames brings before the node, so the component finds them loaded. The options passed the checks of the type. The default returns the value of every property marked `asset`, with the type of its extension and no options, and a type that loads an asset another way overrides it. A path may be empty.
    [[nodiscard]] virtual std::vector<Asset> getAssets(const core::Json& options) const;

    // The names of the events that the components of the type tell, such as `arrive`, or none. A component may tell more that only it knows, such as those that a behavior graph names.
    [[nodiscard]] virtual std::span<const std::string> getEvents() const noexcept {
        return {};
    }

    // Calls the slot with the value of each event of the name that the component tells, until the component leaves its node, as `Component::on` does. The default hears what the code of the type tells with `NodesPlugin::emit`, and a type that keeps typed signals of its own connects to those instead. Throws `std::invalid_argument` for a name that the component does not tell.
    virtual core::Connection listen(const Component& component, std::string_view event, ComponentEvents::Slot slot, ComponentEvents::Options options) const;

    // Makes the pool that keeps the components of this type in the tree, which lives as long as the tree.
    [[nodiscard]] virtual std::unique_ptr<ComponentPool> createPool(NodeTree& tree) const = 0;

    // Runs once before any tree runs a phase that the type names, after its pools gathered their questions, for a type that asks code of the app what its pools need, such as the weights of a blend, which then sees no pool that walks its components. The default does nothing.
    virtual void startPhase(Phase phase, float seconds) const;

    // Runs once after every tree ran a phase that the type names, for a type whose work spans the trees, such as a type of Lua that calls its script once for the components that its pools ran. The default does nothing.
    virtual void finishPhase(Phase phase, float seconds) const;

    // Goes on as the type that a hot reload adds under the same name, which this type takes everything of, so its components stay on their nodes and run the new code. Returns false for a type that cannot, as the default does, whose components then leave with it.
    [[nodiscard]] virtual bool takeOver(ComponentType& added);

    [[nodiscard]] bool runsIn(Phase phase) const noexcept;
    [[nodiscard]] bool supports(Dimension dimension) const noexcept;

  protected:
    // Writes the options over the values of an object of the type of `getValues`, such as the settings of a component with their defaults.
    void readOptions(void* object, const core::Json& options) const;

  private:
    friend class ComponentTypes;

    const core::TypeDescriptor& values;

    // Whether the type is one of the engine and whether an added type answers its name, which the registry tells.
    mutable bool covered = false;
    mutable bool builtIn = false;
};

} // namespace haylen::nodes
