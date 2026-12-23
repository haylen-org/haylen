#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "support/GltfFiles.hpp"

namespace haylen::test {

// A house of a glTF file with behavior graphs of `KHR_interactivity`. The root `House`, the node 0, holds the triangle `Door`, the node 1 at x 1, the point light `Lamp`, the node 2, and the camera `Lens`, the node 3, and the root `Glass`, the node 4, holds the same triangle one meter in front of the door and takes no pointer. Both triangles draw with the material `Paint`, and the animation `Raise` moves the door from its place 4 meters up in 2 seconds.
class BehaviorModel final {
  public:
    // The path of the house in the package of `getPackageFiles`.
    static constexpr std::string_view kPath = "house.glb";

    // The house with its graphs. The graph `house` moves the door to the `height` of the event `door:open`, sets its variable `open` and answers with the event `door:opened`, tells of each press of the door with `door:pressed` and of the pointer over it with `door:hover`. The graph `raise` plays the animation once it starts, and the graph `broken` breaks a rule of the extension.
    [[nodiscard]] static GltfFiles::File file();

    // The house whose one graph, `custom`, runs the operation `test/run` of the extension `VENDOR_test`, which the event `go` activates. The node takes the float `amount` of 3 and the reference `node` to the door with the number `factor` of 2 in its configuration, and what its flow `out` activates sends the event `done` with its float output `result`.
    [[nodiscard]] static GltfFiles::File customFile();

    // An app package in memory that holds the files, by their paths in its `content` folder.
    [[nodiscard]] static std::map<std::string, std::string> getPackageFiles();
    [[nodiscard]] static std::map<std::string, std::string> getPackageFiles(const std::map<std::string, GltfFiles::File>& files);

  private:
    // The house with the graphs.
    [[nodiscard]] static GltfFiles::File build(std::vector<core::Json> graphs);
};

} // namespace haylen::test
