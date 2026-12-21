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
#include "runtime/Owners.hpp"

namespace haylen::lua::nodes {

// A component type that Lua describes, whose values live in C++ and whose script runs once for each phase it names with the nodes whose components its pools ran, after the pools of every tree, so a script never runs once per node.
class ScriptedComponentType final : public haylen::nodes::ComponentType {
  public:
    // A component type of Lua holds at most this many properties.
    static constexpr std::size_t kMaxProperties = 64;

    struct Property {
        std::string name;
        haylen::core::Variant defaultValue;
    };

    struct Definition {
        std::string name;
        std::vector<haylen::nodes::Dimension> dimensions;
        std::vector<Phase> phases;

        // The properties in the order of their names.
        std::vector<Property> properties;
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
    [[nodiscard]] std::span<const Phase> getPhases() const noexcept override {
        return definition.phases;
    }
    [[nodiscard]] std::unique_ptr<haylen::nodes::ComponentPool> createPool(haylen::nodes::NodeTree& tree) const override;
    void finishPhase(Phase phase, float seconds) const override;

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
        void run(Phase phase, const Batch& batch) override;

      private:
        const ScriptedComponentType& owner;
        std::vector<haylen::core::Variant> values;
        std::size_t count = 0;
    };

    static std::array<std::size_t, kMaxProperties> makeSlots() noexcept;
    static haylen::core::Variant readSlot(const void* context, const void* object);
    static void writeSlot(const void* context, void* object, const haylen::core::Variant& value);
    [[nodiscard]] static std::string getValuesName(std::string_view name);
    [[nodiscard]] static bool isAnimated(haylen::core::Variant::Kind kind) noexcept;

    void callScript(lua_State* L, Phase phase, float seconds) const;

    // The place of each property in the values of a component, which the accessors of every type of Lua share as their contexts, so a type of values outlives the component type that registered it.
    static const std::array<std::size_t, kMaxProperties> kSlots;

    Definition definition;
    const haylen::nodes::ComponentTypes& registry;
    lua_State* main;
    std::shared_ptr<lua::Owners::Function> script;

    // The nodes that the pools ran in each phase, and the ones that the script receives while it runs.
    mutable std::array<std::vector<haylen::nodes::Node>, 3> pending;
    mutable std::vector<haylen::nodes::Node> running;
};

} // namespace haylen::lua::nodes
