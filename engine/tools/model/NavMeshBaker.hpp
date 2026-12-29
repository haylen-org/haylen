#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/navigation/NavMeshSettings3D.hpp"
#include "haylen/3d/navigation/SourceGeometry3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "model/StillNodes.hpp"

namespace haylen::tools::model {

// Bakes the ground of the scene that a glTF file of an app shows into a navigation mesh, a `.navmesh3d` file of the content that the built-in backend `recast` of 3D navigation reads. The meshes that stand still make the geometry, and what the file or the app moves stays out of it, since an obstacle carves it while the app runs.
class NavMeshBaker final {
  public:
    // The settings of the mesh, whose filters are on unless an option turns them off. The type `NavMeshBake` of the type registry describes them.
    struct Options {
        navigation3d::NavMeshSettings3D settings{};
        bool noFilterLowObstacles = false;
        bool noFilterLedges = false;
        bool noFilterLowCeilings = false;

        static void describe(core::TypeBuilder<Options>& type);
    };

    // The area of a node and of everything under it, besides the nodes under it that have an area of their own. Where two surfaces meet within a step, the area named later wins.
    struct Area {
        std::string node{};
        std::string name{};
    };

    struct Request {
        std::filesystem::path app{};
        std::string model{};
        std::string output{};
        std::vector<std::string> moving{};
        std::vector<Area> areas{};
        Options options{};
    };

    // What the bake read and wrote, with the names of the nodes that it left out because they move or the file hides them.
    struct Result {
        std::size_t triangles = 0;
        std::size_t tiles = 0;
        std::size_t polygons = 0;
        std::size_t bytes = 0;
        std::vector<std::string> leftOut{};
    };

    // Throws `std::invalid_argument` with a sentence that says what to change for an output of another type, a name that no node or several nodes have, a scene without a mesh that stands still, settings out of their range and a scene where the agent finds no ground, and the errors of the glTF reader for a file it refuses.
    [[nodiscard]] static Result bake(const Request& request);

  private:
    NavMeshBaker(const graphics3d::ModelData3D& source, const Request& request, const StillNodes& nodes);

    [[nodiscard]] static std::filesystem::path placeOutput(const Request& request);
    [[nodiscard]] static navigation3d::NavMeshSettings3D makeSettings(const Options& options);
    void visit(std::size_t node, const std::string& area);
    void addMesh(std::size_t node, const std::string& area);
    [[nodiscard]] bool showsMesh(std::size_t node) const;

    const graphics3d::ModelData3D& model;
    const StillNodes& still;
    std::vector<std::optional<std::string>> areas;
    navigation3d::SourceGeometry3D geometry;
    std::vector<std::string> leftOut;
};

} // namespace haylen::tools::model
