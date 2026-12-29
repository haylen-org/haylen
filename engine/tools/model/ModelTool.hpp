#pragma once

#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "common/CommandLine.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "model/ClipPreparer.hpp"
#include "model/NavMeshBaker.hpp"
#include "model/ProbeRooms.hpp"

namespace haylen::tools::model {

// The command line of `haylen-model`, the host tool that the tooling runs from the desktop SDK to prepare the models, the textures and the icons of apps with the format library of the engine: it prepares their glTF files for the devices that draw them, encodes their images into KTX2 textures, draws the pictures of their icons, combines the meshes of their nodes, bakes the convex hulls of their colliders, the pieces of their breakable nodes and the impostors of their models, bakes the light of the scenes that they show into lightmaps and probes, bakes the ground of those scenes into navigation meshes and bakes their clips into vertex animations for crowds. Every command writes the same bytes for the same inputs and options.
class ModelTool final {
  public:
    ModelTool(std::ostream& output, std::ostream& errors);

    // Runs a command line without the name of the tool, and returns the exit code of the process.
    int run(std::span<const std::string> arguments);

  private:
    void dispatch(std::span<const std::string> arguments);
    void runBoolean(common::CommandLine& arguments);
    void runCollision(common::CommandLine& arguments);
    void runFracture(common::CommandLine& arguments);
    void runIcon(common::CommandLine& arguments);
    void runImpostors(common::CommandLine& arguments);
    void runLightmaps(common::CommandLine& arguments);

    // Where the probes of a room stand and how large their box is, as the end of a sentence.
    [[nodiscard]] static std::string describeRoom(const ProbeRooms::Room& room);
    void runNavMesh(common::CommandLine& arguments);

    // Reads the areas of `--areas`, each the name of a node and an area apart by an equals sign, such as `Lake=water`.
    [[nodiscard]] static std::vector<NavMeshBaker::Area> takeAreas(common::CommandLine& arguments);

    // Reads the box of `--bounds`, six numbers in meters, or nothing without the option.
    [[nodiscard]] static std::optional<math::Box3D> takeBounds(common::CommandLine& arguments);
    void runPrepare(common::CommandLine& arguments);
    void runTexture(common::CommandLine& arguments);
    void runVertexAnimation(common::CommandLine& arguments);
    // Reads the color of an option, such as `#87B5E0`.
    [[nodiscard]] static math::Color takeColor(std::string_view name, const std::string& text);
    void reportDropped(std::span<const std::string> extensions);
    // Reads the clips of `--clips`, each a name, a start and an end in seconds apart by colons, such as `walk:0:1.2`.
    [[nodiscard]] static std::vector<ClipPreparer::Cut> takeClips(common::CommandLine& arguments);

    std::ostream& output;
    std::ostream& errors;
};

} // namespace haylen::tools::model
