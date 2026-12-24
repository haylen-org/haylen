#pragma once

#include <cstddef>
#include <string_view>
#include <vector>

#include "haylen/3d/nodes/BehaviorGraphData3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// Writes one behavior graph of `KHR_interactivity` as the JSON of a glTF file, the way back of `BehaviorParser3D`. The fields of the graph win over the JSON that they came from, whose keys that the graph does not hold, such as the values of a custom type, stay as they are.
class BehaviorWriter3D final {
  public:
    // The JSON of a graph over the JSON `source` that the file gave it, or over none. A graph that holds only its problem comes back as the file gave it. Throws `std::invalid_argument` for a value with an infinite number, which JSON does not hold.
    [[nodiscard]] static core::Json write(const nodes3d::BehaviorGraphData3D& graph, const core::Json& source);

  private:
    explicit BehaviorWriter3D(const core::Json& source);

    void writeGraph(const nodes3d::BehaviorGraphData3D& graph);
    void writeVariable(const nodes3d::BehaviorGraphData3D::Variable& variable, core::Json& object);
    void writeEvent(const nodes3d::BehaviorGraphData3D::Event& event, core::Json& object);
    void writeDeclaration(const nodes3d::BehaviorGraphData3D::Declaration& declaration, core::Json& object);
    void writeNode(const nodes3d::BehaviorGraphData3D::Node& node, core::Json& object);
    void writeInput(const nodes3d::BehaviorGraphData3D::Input& input, core::Json& object);
    static void writeFlow(const nodes3d::BehaviorGraphData3D::Flow& flow, core::Json& object);
    void writeSockets(core::Json& object, std::string_view key, const std::vector<nodes3d::BehaviorGraphData3D::Socket>& sockets);

    // Writes the type of a value by its place in the list of types, which the graph gains when it lacks the type, and keeps the place that the object names when it has that type.
    void writeType(core::Json& object, nodes3d::BehaviorValue3D::Type type);

    // Writes the type of a constant and its value, which a value that its type starts with leaves out.
    void writeConstant(core::Json& object, const nodes3d::BehaviorGraphData3D::Constant& constant);

    // The item of a list or an object of the file, or an empty object for one that it lacks.
    [[nodiscard]] static core::Json copyItem(const core::Json& holder, std::size_t index);
    [[nodiscard]] static core::Json copyItem(const core::Json& holder, std::string_view key);

    core::Json root;
    std::vector<nodes3d::BehaviorValue3D::Type> types{};
};

} // namespace haylen::gltf
