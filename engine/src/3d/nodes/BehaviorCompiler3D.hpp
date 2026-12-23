#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/nodes/BehaviorGraph3D.hpp"
#include "haylen/3d/nodes/BehaviorGraphData3D.hpp"
#include "haylen/3d/nodes/BehaviorOperations3D.hpp"
#include "haylen/3d/nodes/BehaviorSetup3D.hpp"

namespace haylen::nodes3d {

// One compilation of `BehaviorGraph3D::compile`: it checks the lists of the graph, makes every node through the factory of its operation in the order of the file, since a node takes values only from the ones before it, and then joins the flows, which lead only to the ones after it.
class BehaviorCompiler3D final {
  public:
    BehaviorCompiler3D(BehaviorGraphData3D description, const BehaviorOperations3D& registry);

    [[nodiscard]] std::shared_ptr<const BehaviorGraph3D> compile();

  private:
    void checkEvents() const;
    void checkDeclarations() const;
    void addNode(std::size_t index);
    void readTypes(BehaviorSetup3D& setup) const;
    void addInputs(const BehaviorSetup3D& setup, BehaviorGraph3D::Node& node);
    void addOutputs(BehaviorSetup3D& setup, BehaviorGraph3D::Node& node);
    void joinFlows(std::size_t index);

    // Declares the sockets that the file gives an operation that the engine does not know.
    static void addDeclared(BehaviorSetup3D& setup, const BehaviorGraphData3D::Declaration& declaration);
    std::uint32_t addValue(BehaviorGraphData3D::Constant value);
    [[noreturn]] static void fail(const std::string& problem);

    std::shared_ptr<BehaviorGraph3D> graph;
    const BehaviorOperations3D& operations;

    // The ids of the outputs, the input flows and the output flows of each node, which only the compilation needs.
    std::vector<std::vector<std::string>> outputIds;
    std::vector<std::vector<std::string>> entryIds;
    std::vector<std::vector<std::string>> flowIds;
};

} // namespace haylen::nodes3d
