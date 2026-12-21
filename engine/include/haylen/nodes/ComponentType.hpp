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

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::nodes3d {
class NodeTree3D;
}

namespace haylen::nodes {

class ComponentPool;

// A kind of component that the nodes of 3D trees hold, such as a body or an agent. A type describes its properties for inspectors and for saving, names the phases of the frame it runs in, and makes for every tree the pool that keeps the components of that tree in arrays, so one call runs every component of the type in a phase. Built-in types and the types of plugins register alike, in the registry of `Nodes3DPlugin`.
class ComponentType {
  public:
    // The phases of the frame that the 3D nodes plugin runs: with the fixed steps, before the scenes update and after them.
    enum class Phase : std::uint8_t {
        FixedUpdate,
        Update,
        LateUpdate,
    };

    // The kind of value of a property, as it reaches JSON and Lua.
    enum class Kind : std::uint8_t {
        Boolean,
        Number,
        Integer,
        String,
        Vec3,
        Quat,
        Json,
    };

    struct Property {
        std::string name{};
        Kind kind = Kind::Number;
        core::Json defaultValue{};
        std::string description{};
    };

    ComponentType() = default;
    virtual ~ComponentType() = default;

    ComponentType(const ComponentType&) = delete;
    ComponentType& operator=(const ComponentType&) = delete;

    [[nodiscard]] virtual std::string_view getName() const noexcept = 0;
    [[nodiscard]] virtual std::span<const Phase> getPhases() const noexcept = 0;
    [[nodiscard]] virtual std::span<const Property> getProperties() const noexcept = 0;

    // Makes the pool that keeps the components of this type in the tree, which lives as long as the tree.
    [[nodiscard]] virtual std::unique_ptr<ComponentPool> createPool(nodes3d::NodeTree3D& tree) const = 0;

    [[nodiscard]] bool runsIn(Phase phase) const noexcept;

    // Returns the property with the name, or null.
    [[nodiscard]] const Property* findProperty(std::string_view name) const noexcept;
};

} // namespace haylen::nodes

namespace haylen::core {

template <> struct EnumNames<haylen::nodes::ComponentType::Phase> : EnumTable<haylen::nodes::ComponentType::Phase> {
    static constexpr std::array<Entry, 3> kNames{{{"fixedUpdate", Value::FixedUpdate}, {"update", Value::Update}, {"lateUpdate", Value::LateUpdate}}};
};

template <> struct EnumNames<haylen::nodes::ComponentType::Kind> : EnumTable<haylen::nodes::ComponentType::Kind> {
    static constexpr std::array<Entry, 7> kNames{{{"boolean", Value::Boolean}, {"number", Value::Number}, {"integer", Value::Integer}, {"string", Value::String}, {"vec3", Value::Vec3}, {"quat", Value::Quat}, {"json", Value::Json}}};
};

} // namespace haylen::core
