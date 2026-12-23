#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "haylen/3d/nodes/BehaviorGraph3D.hpp"
#include "haylen/3d/nodes/BehaviorPlayer3D.hpp"
#include "haylen/3d/nodes/BehaviorPointer3D.hpp"
#include "haylen/3d/nodes/BehaviorTarget3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"

namespace haylen::nodes3d {

// One run of a node of a behavior graph, through which its operation reads the inputs, writes the outputs and activates the flows that its factory declared, each by its place among them.
class BehaviorCall3D final {
  public:
    BehaviorCall3D(BehaviorPlayer3D& behavior, std::uint32_t index) noexcept : player(behavior), place(index), node(behavior.getGraph().getNodes()[index]) {}

    // The value of an input, which holds until the call returns.
    [[nodiscard]] const BehaviorValue3D& getInput(std::size_t index);

    // Reads every input, which an operation does before it changes what an input may read, such as a variable.
    void readInputs();

    // The values of a run of the inputs, one after another, which hold until the next call that collects or finds a property.
    [[nodiscard]] std::span<const BehaviorValue3D> collectInputs(std::size_t first, std::size_t count);

    void setOutput(std::size_t index, const BehaviorValue3D& value);
    [[nodiscard]] const BehaviorValue3D& getOutput(std::size_t index) const;

    // Activates an output flow once the call returns. Several flows run in the order of their calls, each to its end before the next one.
    void follow(std::size_t flow);

    // Runs the node again with a step once every flow that the call activated ended, such as the next round of a loop.
    void resume(std::uint32_t step);

    // The output flow, for what activates it later, such as a delay.
    [[nodiscard]] BehaviorGraph3D::Flow getFlow(std::size_t flow) const;

    // A whole number that the player keeps for the node between its runs.
    [[nodiscard]] std::int64_t& getState(std::size_t index);

    // The property that a pointer names with the inputs from `firstInput` on as its parameters, or none. The node keeps what it found in its state `slot`.
    [[nodiscard]] std::optional<BehaviorTarget3D::Property> findProperty(const BehaviorPointer3D& pointer, std::size_t firstInput, std::size_t slot);

    [[nodiscard]] std::uint32_t getNode() const noexcept {
        return place;
    }
    [[nodiscard]] BehaviorPlayer3D& getPlayer() const noexcept {
        return player;
    }

  private:
    BehaviorPlayer3D& player;
    std::uint32_t place = 0;
    const BehaviorGraph3D::Node& node;
};

} // namespace haylen::nodes3d
