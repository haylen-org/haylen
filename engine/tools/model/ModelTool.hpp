#pragma once

#include <ostream>
#include <span>
#include <string>

#include "common/CommandLine.hpp"

namespace haylen::tools::model {

// The command line of `haylen-model`, the host tool that the tooling runs from the desktop SDK to prepare the models and textures of apps with the format library of the engine: it prepares the meshes of their glTF files for the GPU, converts their OpenEXR images into KTX2 textures and bakes the convex hulls of the colliders and the pieces of the breakable nodes of their glTF files. Every command writes the same bytes for the same inputs and options.
class ModelTool final {
  public:
    ModelTool(std::ostream& output, std::ostream& errors);

    // Runs a command line without the name of the tool, and returns the exit code of the process.
    int run(std::span<const std::string> arguments);

  private:
    void dispatch(std::span<const std::string> arguments);
    void runCollision(common::CommandLine& arguments);
    void runFracture(common::CommandLine& arguments);
    void runPrepare(common::CommandLine& arguments);
    void runTexture(common::CommandLine& arguments);

    std::ostream& output;
    std::ostream& errors;
};

} // namespace haylen::tools::model
