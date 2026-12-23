#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/nodes/BehaviorGraph3D.hpp"
#include "haylen/3d/nodes/BehaviorGraphData3D.hpp"
#include "haylen/3d/nodes/BehaviorPointer3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::nodes3d {

// One node of a behavior graph while it compiles, which the factory of its operation reads the configuration from and declares its sockets to, in the order that the operation names them by when it runs.
class BehaviorSetup3D final {
  public:
    BehaviorSetup3D(const BehaviorGraphData3D& graph, std::size_t index);

    [[nodiscard]] const BehaviorGraphData3D& getGraph() const noexcept {
        return data;
    }
    [[nodiscard]] const BehaviorGraphData3D::Node& getNode() const noexcept {
        return data.nodes[place];
    }

    // The values of the configuration of the node, or none for a value that the file leaves out or that is of another kind, for which an operation takes its default configuration.
    [[nodiscard]] std::optional<bool> readBool(std::string_view id) const;
    [[nodiscard]] std::optional<std::int32_t> readInt(std::string_view id) const;
    [[nodiscard]] std::optional<std::vector<std::int32_t>> readInts(std::string_view id) const;
    [[nodiscard]] std::optional<std::string> readText(std::string_view id) const;

    // An index of the configuration into a list of the graph with `count` elements, without which the node cannot run. Throws `std::invalid_argument` for one that is missing or outside the list.
    [[nodiscard]] std::size_t readIndex(std::string_view id, std::size_t count) const;

    // The type of the value that the input takes, or none for an input that the node lacks.
    [[nodiscard]] std::optional<BehaviorValue3D::Type> findInput(std::string_view id) const;

    // The type of the value that the input takes. Throws `std::invalid_argument` for an input that the node lacks.
    [[nodiscard]] BehaviorValue3D::Type getInput(std::string_view id) const;

    // Declares an input of a type, and returns its place among the inputs. Throws `std::invalid_argument` for an input that the node lacks or that takes a value of another type.
    std::size_t addInput(std::string_view id, BehaviorValue3D::Type type);

    // Declares the inputs that the parameters of a pointer take, in their order, where `reserved` are the names that the operation takes for its own inputs, which no parameter has.
    void addParameters(const BehaviorPointer3D& pointer, std::initializer_list<std::string_view> reserved);

    // Declares an output with its value before the node writes it, which is the default of the type without one, and returns its place among the outputs.
    std::size_t addOutput(std::string_view id, BehaviorValue3D::Type type);
    std::size_t addOutput(std::string_view id, BehaviorGraphData3D::Constant value);

    // Declares an input flow or an output flow, and returns its place among them.
    std::size_t addEntry(std::string_view id);
    std::size_t addFlow(std::string_view id);

    // The ids of the output flows that the file gives the node, in the order of their UTF-16 units, for an operation whose flows the file names.
    [[nodiscard]] std::vector<std::string> getFlowIds() const;

    // Gives the node a count of whole numbers that each player keeps for it, which start at 0.
    void setStateSize(std::size_t count) noexcept {
        stateSize = count;
    }

    // Makes the node hear an event, whose values its first outputs take unless `carriesValues` is off.
    void setTrigger(BehaviorGraph3D::Trigger::Kind kind, std::size_t index = 0, bool carriesValues = true) {
        trigger = BehaviorGraph3D::Trigger{.kind = kind, .index = index, .carriesValues = carriesValues};
    }

    // Throws `std::invalid_argument` with a sentence that names the node and its operation before the problem.
    [[noreturn]] void fail(std::string_view problem, std::string_view reason = {}) const;

    // The order of the ids of sockets by their UTF-16 units.
    [[nodiscard]] static bool precedes(std::string_view left, std::string_view right);

  private:
    friend class BehaviorCompiler3D;

    struct Output {
        std::string id{};
        BehaviorGraphData3D::Constant value{};
    };

    // Whether the declaration of an operation of an extension holds the socket, which an operation of `KHR_interactivity` itself never declares. A socket that it lacks makes the definition of the operation another one than the file means.
    bool checkDeclared(const std::vector<BehaviorGraphData3D::Socket>& sockets, std::string_view id, BehaviorValue3D::Type type);

    // Forgets what the factory declared.
    void clear();

    void checkCount(std::size_t count, std::string_view sockets) const;
    [[nodiscard]] const core::Json* findSetting(std::string_view id) const;
    [[nodiscard]] const BehaviorGraphData3D::Input* findSource(std::string_view id) const;
    [[nodiscard]] static std::optional<std::int32_t> toInt(const core::Json& value);

    const BehaviorGraphData3D& data;
    std::size_t place = 0;

    // The type of each input of the file, which the compiler finds before the factory runs, and the inputs that the factory declared by their places in the file.
    std::vector<BehaviorValue3D::Type> types{};
    std::vector<std::size_t> declared{};
    std::vector<Output> outputs{};
    std::vector<std::string> entries{};
    std::vector<std::string> flows{};
    std::size_t stateSize = 0;
    bool foreign = false;
    std::optional<BehaviorGraph3D::Trigger> trigger{};
};

} // namespace haylen::nodes3d
