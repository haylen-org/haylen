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
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/Phase.hpp"
#include "runtime/Owners.hpp"
#include "runtime/PropertySlots.hpp"

namespace haylen::lua::nodes {

// A component type that Lua describes, whose values live in C++ and whose script runs once for each phase it names with the nodes whose components its pools ran, after the pools of every tree, so a script never runs once per node.
class ScriptedComponentType final : public haylen::nodes::ComponentType {
  public:
    struct Definition {
        std::string name;
        std::vector<haylen::nodes::Dimension> dimensions;
        std::vector<haylen::nodes::Phase> phases;

        // The properties in the order of their names.
        std::vector<PropertySlots::Property> properties;
    };

    ScriptedComponentType(const haylen::core::TypeDescriptor& valueType, Definition definition, const haylen::nodes::ComponentTypes& types, lua_State* main, std::shared_ptr<lua::Owners::Function> script);

    // Returns the type of the values of the definition in the registry, which a type of the same name and properties added before, such as by a module that reloads, already registered. Throws `std::invalid_argument` for a name of a type of the engine and for a type of the name that holds other properties.
    [[nodiscard]] static const haylen::core::TypeDescriptor& describeValues(haylen::core::TypeRegistry& registry, const Definition& definition);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return definition.name;
    }
    [[nodiscard]] std::span<const haylen::nodes::Dimension> getDimensions() const noexcept override {
        return definition.dimensions;
    }
    [[nodiscard]] std::span<const haylen::nodes::Phase> getPhases() const noexcept override {
        return definition.phases;
    }
    [[nodiscard]] std::unique_ptr<haylen::nodes::ComponentPool> createPool(haylen::nodes::NodeTree& tree) const override;
    void finishPhase(haylen::nodes::Phase phase, float seconds) const override;

  private:
    // The components of the type in one tree, whose values lie in one array with a stride of the count of the properties. Running a phase only records the nodes that are on for the type.
    class Pool final : public haylen::nodes::ComponentPool {
      public:
        explicit Pool(const ScriptedComponentType& componentType) noexcept : ComponentPool(componentType), owner(componentType) {}

        [[nodiscard]] std::size_t size() const noexcept override {
            return count;
        }
        void add(const haylen::nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override;
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override;
        void run(haylen::nodes::Phase phase, const Batch& batch) override;

      private:
        const ScriptedComponentType& owner;
        std::vector<haylen::core::Variant> values;
        std::size_t count = 0;
    };

    [[nodiscard]] static std::string getValuesName(std::string_view name);

    void callScript(lua_State* L, haylen::nodes::Phase phase, float seconds) const;

    Definition definition;
    const haylen::nodes::ComponentTypes& registry;
    lua_State* main;
    std::shared_ptr<lua::Owners::Function> script;

    // The nodes that the pools ran in each phase, and the ones that the script receives while it runs.
    mutable std::array<std::vector<haylen::nodes::Node>, haylen::core::EnumNames<haylen::nodes::Phase>::kNames.size()> pending;
    mutable std::vector<haylen::nodes::Node> running;
};

} // namespace haylen::lua::nodes
