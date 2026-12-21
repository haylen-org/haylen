#pragma once

#include <filesystem>
#include <optional>

namespace haylen::bench {

// Finds the folder that holds `haylen-shaders` with the shader packages of 3D of the build, which a benchmark that draws 3D plays with: a program finds it in `share/haylen/shaders` next to its folder `bin`, as the players of an SDK do, and the test app of a device in the files that it carries.
class BenchmarkShaders final {
  public:
    BenchmarkShaders() = delete;

    [[nodiscard]] static std::optional<std::filesystem::path> find();
};

} // namespace haylen::bench
