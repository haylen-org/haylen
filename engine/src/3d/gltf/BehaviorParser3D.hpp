#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/nodes/BehaviorGraphData3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// Reads one behavior graph of `KHR_interactivity` from the JSON of a glTF file and checks the shape of its types, variables, events, declarations and nodes. `nodes3d::BehaviorGraph3D` checks the operations and the links between the nodes when the graph compiles.
class BehaviorParser3D final {
  public:
    // A graph that breaks a rule comes back with only its name and the sentence that says which one in its `problem`, since the extension leaves the rest of the model as it is.
    [[nodiscard]] static nodes3d::BehaviorGraphData3D parse(const core::Json& graph);

  private:
    void readTypes(const core::Json& graph);
    void readVariables(const core::Json& graph);
    void readEvents(const core::Json& graph);
    void readDeclarations(const core::Json& graph);
    void readNodes(const core::Json& graph);
    void readInputs(const core::Json& object, const std::string& owner, nodes3d::BehaviorGraphData3D::Node& node) const;
    static void readFlows(const core::Json& object, const std::string& owner, nodes3d::BehaviorGraphData3D::Node& node);

    // The sockets under a key of an event or a declaration, with their first values where the object may give them.
    [[nodiscard]] std::vector<nodes3d::BehaviorGraphData3D::Socket> readSockets(const core::Json& object, std::string_view key, const std::string& owner, bool hasValues) const;

    // The value of a type from the list under the key `value`, or the default of the type without one.
    [[nodiscard]] nodes3d::BehaviorGraphData3D::Constant readConstant(const core::Json& object, nodes3d::BehaviorValue3D::Type type, const std::string& owner) const;
    [[nodiscard]] nodes3d::BehaviorValue3D::Type readType(const core::Json& object, const std::string& owner) const;

    // The list under a key of the graph, or null for one that the graph lacks. Throws for a list longer than a graph may hold.
    [[nodiscard]] static const core::Json* findList(const core::Json& graph, std::string_view key, std::size_t limit);
    [[nodiscard]] static const core::Json* findObject(const core::Json& object, std::string_view key, const std::string& owner);
    [[nodiscard]] static const core::Json& readItem(const core::Json& item, const std::string& owner);
    [[nodiscard]] static std::string readText(const core::Json& object, std::string_view key, const std::string& owner);
    [[nodiscard]] static std::size_t readIndex(const core::Json& object, std::string_view key, const std::string& owner);

    // Whether a text follows the syntax of a JSON pointer.
    [[nodiscard]] static bool isPointer(std::string_view text) noexcept;

    [[noreturn]] static void fail(const std::string& sentence);

    nodes3d::BehaviorGraphData3D data{};
};

} // namespace haylen::gltf
