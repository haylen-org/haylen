#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/nodes/BehaviorGraphData3D.hpp"
#include "haylen/3d/nodes/BehaviorOperation3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::nodes3d {

class BehaviorOperations3D;

// A behavior graph that was checked against the rules of `KHR_interactivity` and compiled for the players that run it, which share it. The values of a graph flow only to later nodes and so does its execution, so no graph holds a loop that no operation of it asks for.
class BehaviorGraph3D final {
  public:
    // The most nodes that a graph holds, the most sockets of one kind that a node holds, and the most values that the constants of the graph and the outputs of its nodes hold together, which bound the memory and the work of a player whatever a file writes.
    static constexpr std::size_t kMaxNodes = 65536;
    static constexpr std::size_t kMaxSockets = 1024;
    static constexpr std::size_t kMaxValues = 262144;

    // An input of a node, with the place of its value among the values of the graph and the node that writes it, or `kNone` for a constant.
    struct Input {
        std::uint32_t value = 0;
        std::uint32_t node = kNone;
    };

    // An output flow with the node that it activates and the place of the input flow there, or `kNone` for a flow that activates nothing.
    struct Flow {
        std::uint32_t node = kNone;
        std::uint32_t entry = 0;
    };

    // What activates a node besides the flows that lead to it: the start of the graph, each tick, an event of the app by its index, or the selection or the hover of a node of the file by its index.
    struct Trigger {
        enum class Kind : std::uint8_t {
            Start,
            Tick,
            Event,
            Select,
            HoverIn,
            HoverOut,
        };

        Kind kind = Kind::Start;
        std::size_t index = 0;
        std::uint32_t node = 0;

        // Whether the first outputs of the node take the values of the event before it runs, as those of the operations of the engine do.
        bool carriesValues = true;
    };

    // One node, whose inputs, outputs, flows and counters of its state each are a run of the lists of the graph. A node of an operation that the engine does not know, which an extension defines, has no code and leaves its outputs at their defaults.
    struct Node {
        std::string operation{};
        std::shared_ptr<const BehaviorOperation3D> code{};
        std::uint32_t firstInput = 0;
        std::uint32_t inputCount = 0;
        std::uint32_t firstOutput = 0;
        std::uint32_t outputCount = 0;
        std::uint32_t firstFlow = 0;
        std::uint32_t flowCount = 0;
        std::uint32_t firstState = 0;

        // Whether other nodes read the outputs of the node as they evaluate it, which a node without input flows and events is.
        bool pure = true;
    };

    static constexpr std::uint32_t kNone = std::numeric_limits<std::uint32_t>::max();

    // Checks and compiles a graph with the operations that the registry holds. Throws `std::invalid_argument` with the sentence that says which node, variable or event breaks which rule.
    [[nodiscard]] static std::shared_ptr<const BehaviorGraph3D> compile(BehaviorGraphData3D description, const BehaviorOperations3D& operations);

    // The variables, the events and the names of the graph, whose list of nodes the compiled one replaces.
    [[nodiscard]] const BehaviorGraphData3D& getData() const noexcept {
        return data;
    }

    [[nodiscard]] const std::vector<Node>& getNodes() const noexcept {
        return nodes;
    }
    [[nodiscard]] const std::vector<Input>& getInputs() const noexcept {
        return inputs;
    }
    [[nodiscard]] const std::vector<Flow>& getFlows() const noexcept {
        return flows;
    }
    [[nodiscard]] const std::vector<Trigger>& getTriggers() const noexcept {
        return triggers;
    }

    // The constants of the graph and the first values of the outputs of its nodes.
    [[nodiscard]] const std::vector<BehaviorGraphData3D::Constant>& getValues() const noexcept {
        return values;
    }

    // The count of the counters that the nodes keep between their activations.
    [[nodiscard]] std::size_t getStateSize() const noexcept {
        return stateSize;
    }

    [[nodiscard]] std::optional<std::size_t> findVariable(std::string_view name) const noexcept;
    [[nodiscard]] std::optional<std::size_t> findEvent(std::string_view id) const noexcept;

  private:
    friend class BehaviorCompiler3D;

    BehaviorGraph3D() = default;

    BehaviorGraphData3D data{};
    std::vector<Node> nodes{};
    std::vector<Input> inputs{};
    std::vector<Flow> flows{};
    std::vector<Trigger> triggers{};
    std::vector<BehaviorGraphData3D::Constant> values{};
    std::size_t stateSize = 0;
};

} // namespace haylen::nodes3d

namespace haylen::core {

template <> struct EnumNames<haylen::nodes3d::BehaviorGraph3D::Trigger::Kind> : EnumTable<haylen::nodes3d::BehaviorGraph3D::Trigger::Kind> {
    static constexpr std::array<Entry, 6> kNames{{{"start", Value::Start}, {"tick", Value::Tick}, {"event", Value::Event}, {"select", Value::Select}, {"hoverIn", Value::HoverIn}, {"hoverOut", Value::HoverOut}}};
};

} // namespace haylen::core
