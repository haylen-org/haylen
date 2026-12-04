#pragma once

#include <filesystem>

namespace haylen::test {

// Finds the folder that holds `haylen-shaders` with the shader packages of 3D of the build, which the engine fixtures play with as the players of an SDK do: a program of a machine finds it through the paths file next to it, and the page of the web build in the folder of its virtual file system that it preloads.
class TestShaders final {
  public:
    TestShaders() = delete;

    [[nodiscard]] static std::filesystem::path getFolder();
};

} // namespace haylen::test
