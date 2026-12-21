#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/nodes/Dimension.hpp"

namespace haylen::nodes {

class ComponentPool;
class NodeTree;

// A kind of component that nodes hold, such as a sprite, a body or an agent. A type names the dimensions whose nodes take it and the phases of the frame it runs in, describes the values of one component through the type registry, and makes for every tree the pool that keeps the components of that tree in arrays, so one call runs every component of the type in a phase. Built-in types and the types of plugins register alike, in the `ComponentTypes` of the nodes plugin.
class ComponentType {
  public:
    // The phases of the frame that the nodes plugin runs: with the fixed steps, before the scenes update and after them.
    enum class Phase : std::uint8_t {
        FixedUpdate,
        Update,
        LateUpdate,
    };

    // Takes the type of the values of one component in the type registry of the engine, which outlives the component type.
    explicit ComponentType(const core::TypeDescriptor& valueType) noexcept : values(valueType) {}
    virtual ~ComponentType() = default;

    ComponentType(const ComponentType&) = delete;
    ComponentType& operator=(const ComponentType&) = delete;

    // The name that apps find the type by, with the dimension of a type of one dimension, such as `sprite2d`.
    [[nodiscard]] virtual std::string_view getName() const noexcept = 0;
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

    // Makes the pool that keeps the components of this type in the tree, which lives as long as the tree.
    [[nodiscard]] virtual std::unique_ptr<ComponentPool> createPool(NodeTree& tree) const = 0;

    // Runs once after every tree ran a phase that the type names, for a type whose work spans the trees, such as a type of Lua that calls its script once for the components that its pools ran. The default does nothing.
    virtual void finishPhase(Phase phase, float seconds) const;

    [[nodiscard]] bool runsIn(Phase phase) const noexcept;
    [[nodiscard]] bool supports(Dimension dimension) const noexcept;

  private:
    const core::TypeDescriptor& values;
};

} // namespace haylen::nodes

namespace haylen::core {

template <> struct EnumNames<haylen::nodes::ComponentType::Phase> : EnumTable<haylen::nodes::ComponentType::Phase> {
    static constexpr std::array<Entry, 3> kNames{{{"fixedUpdate", Value::FixedUpdate}, {"update", Value::Update}, {"lateUpdate", Value::LateUpdate}}};
};

} // namespace haylen::core
