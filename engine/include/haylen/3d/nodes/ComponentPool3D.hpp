#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/3d/nodes/ComponentType3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::nodes3d {

// The components of one type in one tree, which the pool keeps in arrays by a dense index that the component store hands it: the store adds at the end and removes by moving the last component into the place that frees. A pool runs no Lua and never changes the components of the tree while it runs a phase.
class ComponentPool3D {
  public:
    // The components that a phase runs: the node of each component and whether that node is on in the hierarchy, by the index of the component.
    struct Batch {
        std::span<const Node3D> nodes{};
        std::span<const std::uint8_t> active{};
        float deltaSeconds = 0.0F;
    };

    // A property of the type of the pool and the value that a component takes for it.
    struct Value {
        const core::TypeDescriptor::Property* property = nullptr;
        core::Variant value{};
    };

    explicit ComponentPool3D(const ComponentType3D& owner) noexcept : type(owner) {}
    virtual ~ComponentPool3D() = default;

    ComponentPool3D(const ComponentPool3D&) = delete;
    ComponentPool3D& operator=(const ComponentPool3D&) = delete;

    // Adds the component of a node after the components of the pool, from the settings of the type with the values written over them. Throws `std::invalid_argument` for a value that the component refuses, before it adds anything.
    virtual void add(const Node3D& node, std::span<const Value> values) = 0;

    // Removes the component at the index, whose place the last component takes.
    virtual void remove(std::size_t index) = 0;

    // Reads and writes a property of the type on the component at the index, with the errors of `add` for a value it refuses.
    [[nodiscard]] virtual core::Variant get(std::size_t index, const core::TypeDescriptor::Property& property) const = 0;
    virtual void set(std::size_t index, const core::TypeDescriptor::Property& property, const core::Variant& value) = 0;

    // Adds the copy of the component at the index for the node of a clone, after the components of the pool. The clone has every one of its nodes in the tree by then, parents first. A type whose components hold state that their properties do not carry, such as a shared resource or what they did so far, overrides it to copy that state too. The default adds the copy from the properties that the type marks to save.
    virtual void copy(std::size_t index, const Node3D& node);

    // Runs every component of the batch in a phase that the type names. A component whose node is off rests.
    virtual void run(ComponentType3D::Phase phase, const Batch& batch) = 0;

    // Whether a component whose node is on moves by itself, such as an animator that plays, by whether each node is on, so an app that redraws on change keeps drawing while it moves. The default moves nothing.
    [[nodiscard]] virtual bool isAnimating(std::span<const std::uint8_t>) const {
        return false;
    }

    [[nodiscard]] const ComponentType3D& getType() const noexcept {
        return type;
    }

  protected:
    // Throws `std::invalid_argument` for a number or a vector that is not finite, which no property of a component takes, with the property and the component named.
    void requireFinite(const core::TypeDescriptor::Property& property, const core::Variant& value) const;

  private:
    const ComponentType3D& type;
};

} // namespace haylen::nodes3d
