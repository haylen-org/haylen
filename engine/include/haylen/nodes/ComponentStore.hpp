#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/ComponentTypes.hpp"

namespace haylen::nodes3d {
class NodeTree3D;
}

namespace haylen::nodes {

// The components of the nodes of one tree, one pool for each type that a node of the tree holds. A node holds at most one component of each type. Its components go with it, a clone of the node holds copies of them made from what they save, and they rest while the node is off in the hierarchy.
class ComponentStore final {
  public:
    // The pool that keeps a component and the index of the component in it, which stays right until a component of the pool goes.
    struct Place {
        ComponentPool& pool;
        std::size_t index = 0;
    };

    explicit ComponentStore(nodes3d::NodeTree3D& owner) noexcept : tree(owner) {}

    ComponentStore(const ComponentStore&) = delete;
    ComponentStore& operator=(const ComponentStore&) = delete;

    // Adds a component of the type to a node of the tree from its options. Throws `std::invalid_argument` when the node holds a component of the type already, and the errors of the pool for the options.
    void add(const nodes3d::Node3D& node, const std::shared_ptr<const ComponentType>& type, const core::Json& options);

    // Removes the component of the type from the node, or does nothing for a node without one.
    void remove(const nodes3d::Node3D& node, const ComponentType& type);

    [[nodiscard]] bool has(const nodes3d::Node3D& node, const ComponentType& type) const;

    // Finds the component of the type that the node holds, so a type reaches the state of one component through its own pool, as a typed handle of the type does. Throws `std::invalid_argument` for a node without one.
    [[nodiscard]] Place locate(const nodes3d::Node3D& node, const ComponentType& type);

    // Returns the types of the components of the node, in the order the tree first held each type.
    [[nodiscard]] std::vector<std::shared_ptr<const ComponentType>> getTypes(const nodes3d::Node3D& node) const;

    // Reads and writes a property of the component of the type that the node holds. Throws `std::invalid_argument` for a node without one, and the errors of the pool.
    [[nodiscard]] core::Json get(const nodes3d::Node3D& node, const ComponentType& type, std::string_view property) const;
    void set(const nodes3d::Node3D& node, const ComponentType& type, std::string_view property, const core::Json& value);

    // Returns the components of the node as an object of the options of each component by the name of its type, or the options of its component of one type.
    [[nodiscard]] core::Json save(const nodes3d::Node3D& node) const;
    [[nodiscard]] core::Json save(const nodes3d::Node3D& node, const ComponentType& type) const;

    // Adds the components of an object that `save` wrote, whose types the registry names. Throws `std::invalid_argument` for a type that the registry lacks, before it adds anything.
    void load(const nodes3d::Node3D& node, const core::Json& components, const ComponentTypes& registry);

    // Runs every pool whose type runs in the phase, with the time of the phase.
    void run(ComponentType::Phase phase, float deltaSeconds);

    // Whether a component of the tree moves by itself, as its pool answers.
    [[nodiscard]] bool isAnimating() const;

    // The number of components of every type.
    [[nodiscard]] std::size_t size() const noexcept;

  private:
    friend class nodes3d::NodeTree3D;

    // The components of one type: the pool with their state, and the node of each component, whether that node is on, and the index of the component of each node by the key of the node.
    struct Pool {
        std::shared_ptr<const ComponentType> type{};
        std::unique_ptr<ComponentPool> components{};
        std::vector<nodes3d::Node3D> nodes{};
        std::vector<std::uint8_t> active{};
        std::unordered_map<std::uint64_t, std::size_t> places{};
    };

    [[nodiscard]] Pool* findPool(const ComponentType& type) noexcept;
    [[nodiscard]] const Pool* findPool(const ComponentType& type) const noexcept;
    [[nodiscard]] std::size_t place(const Pool& pool, const nodes3d::Node3D& node) const;
    void track(Pool& pool, const nodes3d::Node3D& node);
    void removeAt(Pool& pool, std::size_t index);

    // The tree calls these as its nodes go, are copied and turn on or off.
    void removeNode(const nodes3d::Node3D& node);
    void copyNode(const nodes3d::Node3D& source, const nodes3d::Node3D& copy);
    void setActive(const nodes3d::Node3D& node, bool value);

    nodes3d::NodeTree3D& tree;
    std::vector<Pool> pools;
};

} // namespace haylen::nodes
