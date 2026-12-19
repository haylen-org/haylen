#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"

namespace haylen::nodes3d {

class ComponentPool3D;
class NodeTree3D;

// A kind of component that the nodes of 3D trees hold, such as a body or an agent. A type describes the properties of its components through the registered type of its settings, which the type registry of the engine holds, names the phases of the frame it runs in, and makes for every tree the pool that keeps the components of that tree in arrays, so one call runs every component of the type in a phase. Built-in types and the types of plugins register alike, in the registry of `Nodes3DPlugin`.
class ComponentType3D {
  public:
    // The phases of the frame that the 3D nodes plugin runs: with the fixed steps, before the scenes update and after them.
    enum class Phase : std::uint8_t {
        FixedUpdate,
        Update,
        LateUpdate,
    };

    explicit ComponentType3D(const core::TypeDescriptor& settings) noexcept : descriptor(settings) {}
    virtual ~ComponentType3D() = default;

    ComponentType3D(const ComponentType3D&) = delete;
    ComponentType3D& operator=(const ComponentType3D&) = delete;

    [[nodiscard]] virtual std::string_view getName() const noexcept = 0;
    [[nodiscard]] virtual std::span<const Phase> getPhases() const noexcept = 0;

    // Makes the pool that keeps the components of this type in the tree, which lives as long as the tree.
    [[nodiscard]] virtual std::unique_ptr<ComponentPool3D> createPool(NodeTree3D& tree) const = 0;

    // The registered type of the settings of a component, whose properties are the properties of every component of this type, with their kinds, marks, ranges and units, and whose defaults are those of a component added without options.
    [[nodiscard]] const core::TypeDescriptor& getDescriptor() const noexcept {
        return descriptor;
    }

    // Returns the property of the name, found once so later reads and writes look up no name. Throws `std::invalid_argument` for a name that the type does not have.
    [[nodiscard]] const core::TypeDescriptor::Property& getProperty(std::string_view name) const;

    [[nodiscard]] bool runsIn(Phase phase) const noexcept;

  protected:
    // Registers the settings `Settings` of a component type through `Settings::describe`, or finds them when a type of the same class registered them in the registry before, as a type made again for another tree of the same engine does.
    template <typename Settings> [[nodiscard]] static const core::TypeDescriptor& describe(core::TypeRegistry& types) {
        const core::TypeDescriptor* found = types.find<Settings>();
        return found != nullptr ? *found : types.add<Settings>();
    }

  private:
    const core::TypeDescriptor& descriptor;
};

} // namespace haylen::nodes3d

namespace haylen::core {

template <> struct EnumNames<haylen::nodes3d::ComponentType3D::Phase> : EnumTable<haylen::nodes3d::ComponentType3D::Phase> {
    static constexpr std::array<Entry, 3> kNames{{{"fixedUpdate", Value::FixedUpdate}, {"update", Value::Update}, {"lateUpdate", Value::LateUpdate}}};
};

} // namespace haylen::core
