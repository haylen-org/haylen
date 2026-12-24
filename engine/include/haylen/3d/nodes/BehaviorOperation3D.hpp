#pragma once

#include <cstddef>
#include <cstdint>

namespace haylen::nodes3d {

class BehaviorCall3D;

// What one node of a compiled behavior graph runs, made once for the node by the factory of its operation, which reads the configuration of the node. It keeps no state, since every player of the graph shares it: the state of a node lives in the player, behind the call.
class BehaviorOperation3D {
  public:
    BehaviorOperation3D() = default;
    BehaviorOperation3D(const BehaviorOperation3D&) = delete;
    BehaviorOperation3D& operator=(const BehaviorOperation3D&) = delete;
    virtual ~BehaviorOperation3D() = default;

    // How many operations of the limit of the player a run of the node counts as on top of the one of every node, for work that grows with the configuration of the node, such as the length of a text.
    [[nodiscard]] virtual std::size_t getExtraCost() const noexcept {
        return 0;
    }

    // Gives a node without input flows and without an event its outputs from its inputs, at most once between two activations of the graph.
    virtual void evaluate(BehaviorCall3D& call) const;

    // Runs an input flow of the node, by its place among the input flows that the factory added, or an event that the node hears with `entry` 0. A node that asked to run again once what it activated ended, with `BehaviorCall3D::resume`, gets the step it named, and `step` is 0 otherwise.
    virtual void activate(BehaviorCall3D& call, std::size_t entry, std::uint32_t step) const;
};

} // namespace haylen::nodes3d
