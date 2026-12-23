#pragma once

#include <cstddef>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/3d/nodes/BehaviorGraph3D.hpp"
#include "haylen/3d/nodes/BehaviorGraphData3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::test {

// Writes a behavior graph node by node, as a file of `KHR_interactivity` holds it, with one declaration for each operation that its nodes run.
class BehaviorGraphBuilder final {
  public:
    using Sockets = std::initializer_list<std::pair<std::string_view, nodes3d::BehaviorValue3D::Type>>;

    // Declares an operation of an extension with the types of its inputs and its outputs, as a file does before its nodes run the operation.
    void declare(std::string_view operation, std::string_view extension, Sockets inputs, Sockets outputs);

    // Adds a node after the ones before it and returns its index.
    std::size_t add(std::string_view operation, std::string_view extension = {});

    // Gives a node a value of its configuration.
    void configure(std::size_t node, std::string_view id, const core::Json& value);

    // Gives an input of a node a constant, the reference to the object of a pointer or the output `socket` of an earlier node.
    void set(std::size_t node, std::string_view id, const nodes3d::BehaviorValue3D& value);
    void refer(std::size_t node, std::string_view id, std::string_view pointer);
    void link(std::size_t node, std::string_view id, std::size_t source, std::string_view socket = "value");

    // Leads an output flow of a node to the input flow `socket` of a later one.
    void flow(std::size_t node, std::string_view id, std::size_t target, std::string_view socket = "in");

    // Adds a node that sends a new event of one value of the type, which the output `socket` of a node gives, and returns the index of the node. The event has the index of `getData().events` before the call.
    std::size_t addReport(std::size_t source, std::string_view socket, nodes3d::BehaviorValue3D::Type type);

    // Adds a node that sends a new event without values and returns the index of the node.
    std::size_t addMark();

    [[nodiscard]] nodes3d::BehaviorGraphData3D& getData() noexcept {
        return data;
    }

    // Compiles the graph with the operations of the engine.
    [[nodiscard]] std::shared_ptr<const nodes3d::BehaviorGraph3D> compile() const;

  private:
    nodes3d::BehaviorGraphData3D data;
};

} // namespace haylen::test
