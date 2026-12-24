#pragma once

#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace haylen::test {

// The files and folders outside its own folder that a test program reads, writes and runs, such as the data of the tests, the shaders that the build compiled for them and the native test library. The build writes them into a file next to each program, named after it with `-paths.json`, which the program reads when it starts, so no object of the tests holds a path of the tree that compiled it and a cache of compiled objects shared by several trees hands every tree objects that find its own files.
class TestPaths final {
  public:
    TestPaths() = delete;

    // Reads the file of the paths of the program that started from the path, which is the first argument of its command line. Throws `std::runtime_error` with a sentence when the file is missing or damaged.
    static void load(const char* program);

    // The folder `engine/tests/data` of the checkout.
    [[nodiscard]] static std::filesystem::path getData();

    // The folder of the build with the shader packages of the sources of `engine/tests/data/shaders`.
    [[nodiscard]] static std::filesystem::path getTestShaders();

    // The folder that holds `haylen-shaders` with the shader packages of 3D of the build.
    [[nodiscard]] static std::filesystem::path getShaders();

    // The native library of the tests and the folder of the build where a test copies it to search it there.
    [[nodiscard]] static std::filesystem::path getNativeTestLibrary();
    [[nodiscard]] static std::filesystem::path getNativeSearchFolder();

    // The library that holds the counter of C as a plugin of an app, whose entry a player loads from the list of "--plugins".
    [[nodiscard]] static std::filesystem::path getPluginTestLibrary();

    // The folders of the desktop player and of the headless player, where the build places the native test library too.
    [[nodiscard]] static std::filesystem::path getPlayerFolder();
    [[nodiscard]] static std::filesystem::path getHeadlessPlayerFolder();

    // The folder where the GPU tests keep the images of the scenes that differ from their references.
    [[nodiscard]] static std::filesystem::path getGpuTestOutput();

    // The folder where the tests of the sample models of glTF keep the images that they drew and the GLB files that they wrote.
    [[nodiscard]] static std::filesystem::path getGltfTestOutput();

    // The folder `docs` of the checkout, whose reference of the Lua API the tests of Lua compare with the modules.
    [[nodiscard]] static std::filesystem::path getDocs();

    // The folder of the build tree that built the program, and the folders of the machine that its compiles map: the repository, the build tree, the cache of the sources of the dependencies and the one of the packages of Varn. Only the builds whose compiler maps every path name them.
    [[nodiscard]] static std::filesystem::path getBuildTree();
    [[nodiscard]] static std::vector<std::filesystem::path> getMachineFolders();

  private:
    [[nodiscard]] static std::filesystem::path get(std::string_view key);

    static std::map<std::string, std::filesystem::path, std::less<>> paths;
};

} // namespace haylen::test
