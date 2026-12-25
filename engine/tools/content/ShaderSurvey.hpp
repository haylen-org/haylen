#pragma once

#include <cstddef>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "graphics/ShaderPackage.hpp"
#include "haylen/gpu/Language.hpp"

namespace haylen::tools::content {

// Measures the shader packages of a folder, such as the staged package of an app, so the tooling knows what a step that works on every stage of a package costs before it runs it.
class ShaderSurvey final {
  public:
    // A package by its path inside the folder: the stages that it holds in each shader language, the mixes of features of 3D among its variants, one for a package without any, and whether it comes from a material graph that lists its features of 3D itself.
    struct Package {
        std::string path;
        std::map<gpu::Language, std::size_t> stages;
        std::size_t mixes = 0;
        bool listed = false;
    };

    ShaderSurvey() = delete;

    // Measures every `.shader` file under the folder, in the order of their paths, reading the index of each one and none of its code. Throws `graphics::ShaderPackageError` with the path of a file that is no shader package of this version of the engine.
    [[nodiscard]] static std::vector<Package> measure(const std::filesystem::path& folder);

  private:
    [[nodiscard]] static std::map<gpu::Language, std::size_t> countStages(const graphics::ShaderPackage& package);
    [[nodiscard]] static std::size_t countMixes(const graphics::ShaderPackage& package);
};

} // namespace haylen::tools::content
