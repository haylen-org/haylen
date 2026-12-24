#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/Node.hpp"

namespace haylen::nodes {

// The components of one type in one tree, which the pool keeps in arrays by a dense index that the component store hands it: the store adds at the end and removes by moving the last component into the place that frees. The values of each component are an object of the type that `ComponentType::getValues` describes, which the store reads and writes by property. A pool runs no Lua and never changes the components of the tree while it runs a phase.
class ComponentPool {
  public:
    // The components that a phase runs: the node of each component and whether that node is on in the hierarchy, by the index of the component.
    struct Batch {
        std::span<const Node> nodes{};
        std::span<const std::uint8_t> active{};
        float deltaSeconds = 0.0F;
    };

    explicit ComponentPool(const ComponentType& componentType) noexcept : type(componentType) {}
    virtual ~ComponentPool() = default;

    ComponentPool(const ComponentPool&) = delete;
    ComponentPool& operator=(const ComponentPool&) = delete;

    [[nodiscard]] const ComponentType& getType() const noexcept {
        return type;
    }

    [[nodiscard]] virtual std::size_t size() const noexcept = 0;

    // Adds the component of a node after the components of the pool, with the default values of its type.
    virtual void add(const Node& node) = 0;

    // Tells the component at the index that it leaves its node, whose other components and children are still there, before the store removes it. The call may run code of the app, which may add, remove and change components, so an override reads nothing of the pool after it, and a component hears it again when that code removes it too. A tree that goes back to a saved step takes components off the nodes that stay without it, and a tree that nothing holds anymore goes without it. The default does nothing.
    virtual void leave(std::size_t index);

    // Removes the component at the index, whose place the last component takes. The call runs no code of the app or of a plugin, since the store and the tree still hold the component, so a pool hands that code to `ComponentStore::endLater`.
    virtual void remove(std::size_t index) = 0;

    // The values of the component at the index, an object of the type that `ComponentType::getValues` describes.
    [[nodiscard]] virtual void* getValues(std::size_t index) noexcept = 0;
    [[nodiscard]] virtual const void* getValues(std::size_t index) const noexcept = 0;

    // Makes the component at the index take its values after the store wrote some of them, such as a vehicle that builds again. Throws `std::invalid_argument` for values that do not go together, which the store reports for the write. The default does nothing.
    virtual void apply(std::size_t index);

    // Moves the properties that the limited tracks of a clip wrote to the nearest values that go together, before `apply` takes them, such as an inner angle of a cone that reached its outer one. The other properties of the component keep their values. The default does nothing, for a type whose properties bound no other.
    virtual void limit(std::size_t index, std::span<const core::TypeDescriptor::Property* const> written);

    // Adds the copy of the component at the index for the node of a clone, after the components of the pool. The clone has every one of its nodes in the tree by then, parents first. The default adds a component and copies every property that can be written. A type whose components hold state that its values do not carry, such as what they did so far, overrides it to copy that state too.
    virtual void copy(std::size_t index, const Node& node);

    // Gathers what the components of the batch ask of the code of the app before any tree runs the phase, which `ComponentType::startPhase` then asks, and runs none of that code itself. The default does nothing.
    virtual void gatherQuestions(Phase phase, const Batch& batch);

    // Runs every component of the batch in a phase that the type names. A component whose node is off rests.
    virtual void run(Phase phase, const Batch& batch) = 0;

    // Whether a component whose node is on moves by itself, such as an animator that plays, by whether each node is on, so an app that redraws on change keeps drawing while it moves. The default moves nothing.
    [[nodiscard]] virtual bool isAnimating(std::span<const std::uint8_t> active) const;

  private:
    const ComponentType& type;
};

} // namespace haylen::nodes
