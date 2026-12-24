#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/Phase.hpp"
#include "nodes/ComponentScript.hpp"
#include "runtime/Owners.hpp"
#include "runtime/PropertySlots.hpp"

namespace haylen::lua::nodes {

// A component type that Lua describes, whose values live in C++. Its function `run` runs once for each phase it names with the nodes whose components its pools ran, and its hooks run for each of those components, both after the pools of every tree, so the engine enters Lua once for each type and phase.
class ScriptedComponentType final : public haylen::nodes::ComponentType {
  public:
    struct Definition {
        std::string name;
        std::vector<haylen::nodes::Dimension> dimensions;
        std::vector<haylen::nodes::Phase> phases;

        // The phases that call `run`, which are among those of the type.
        std::vector<haylen::nodes::Phase> batchPhases;

        // The properties in the order of their names.
        std::vector<PropertySlots::Property> properties;

        // The names of the events that the components tell.
        std::vector<std::string> events;
    };

    ScriptedComponentType(const haylen::core::TypeDescriptor& valueType, Definition definition, const haylen::nodes::ComponentTypes& types, lua_State* main, std::shared_ptr<lua::Owners::Function> function, std::shared_ptr<ComponentScript> hooks);

    // Pushes the `self` of the hooks of the component, or nil for one that no hook ran for yet.
    static void pushSelf(lua_State* L, const haylen::nodes::Component& component);

    // Returns the type of the values of the definition in the registry, which a type of the same name and properties added before, such as by a module that reloads, already registered. Throws `std::invalid_argument` for a name of a type of the engine and for a type of the name that holds other properties.
    [[nodiscard]] static const haylen::core::TypeDescriptor& describeValues(haylen::core::TypeRegistry& registry, const Definition& definition);

    // Whether the registry holds the type of the values of the definition with other properties, which only a restart of the app changes.
    [[nodiscard]] static bool changesValues(const haylen::core::TypeRegistry& registry, const Definition& definition);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return definition.name;
    }
    [[nodiscard]] std::span<const haylen::nodes::Dimension> getDimensions() const noexcept override {
        return definition.dimensions;
    }
    [[nodiscard]] std::span<const haylen::nodes::Phase> getPhases() const noexcept override {
        return definition.phases;
    }
    [[nodiscard]] std::span<const std::string> getEvents() const noexcept override {
        return definition.events;
    }
    [[nodiscard]] std::unique_ptr<haylen::nodes::ComponentPool> createPool(haylen::nodes::NodeTree& tree) const override;
    void finishPhase(haylen::nodes::Phase phase, float seconds) const override;

    // The components keep their values and their `self`, and a type that leaves out a dimension that this one had cannot take them.
    [[nodiscard]] bool takeOver(haylen::nodes::ComponentType& added) override;

  private:
    // The components of the type in one tree, whose values lie in one array with a stride of the count of the properties, next to the scripts of a type with hooks. Running a phase only records the components whose nodes are on for the type.
    class Pool final : public haylen::nodes::ComponentPool {
      public:
        explicit Pool(const ScriptedComponentType& componentType) noexcept : ComponentPool(componentType), owner(componentType) {}
        ~Pool() override;

        [[nodiscard]] std::size_t size() const noexcept override {
            return count;
        }
        void add(const haylen::nodes::Node& node) override;
        void leave(std::size_t index) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override;
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override;
        void run(haylen::nodes::Phase phase, const Batch& batch) override;

        // The script of the component at the index, or null for one that no hook of the type ran for.
        [[nodiscard]] ComponentScript::Instance* findInstance(std::size_t index) const noexcept {
            return instances[index].get();
        }

      private:
        // Lets go of the script of the component, whose `self` the next phase releases.
        void drop(std::size_t index);

        const ScriptedComponentType& owner;
        std::vector<haylen::core::Variant> values;

        // The script of each component, null in a type without hooks and until the first phase after a hot reload that adds some.
        std::vector<std::shared_ptr<ComponentScript::Instance>> instances;
        std::size_t count = 0;
    };

    [[nodiscard]] static std::string getValuesName(std::string_view name);

    // What the pools recorded in one phase: the nodes for `run` and the components for the hooks.
    struct Recorded {
        std::vector<haylen::nodes::Node> nodes{};
        std::vector<std::shared_ptr<ComponentScript::Instance>> instances{};

        void clear() noexcept {
            nodes.clear();
            instances.clear();
        }
    };

    [[nodiscard]] bool isBatchPhase(haylen::nodes::Phase phase) const noexcept;
    void callBatch(lua_State* L, haylen::nodes::Phase phase, float seconds) const;

    Definition definition;
    const haylen::nodes::ComponentTypes& registry;
    lua_State* main;

    // The function `run`, or null for a type without it, and the hooks.
    std::shared_ptr<lua::Owners::Function> batchFunction;
    std::shared_ptr<ComponentScript> script;

    // What the pools recorded in each phase, and what the scripts work on while they run.
    mutable std::array<Recorded, haylen::core::EnumNames<haylen::nodes::Phase>::kNames.size()> pending;
    mutable Recorded running;

    // The scripts whose components a restored step took away or that a hot reload left without hooks, which the next phase releases, since no code of the app runs while a tree goes back.
    mutable std::vector<std::shared_ptr<ComponentScript::Instance>> dropped;
};

} // namespace haylen::lua::nodes
