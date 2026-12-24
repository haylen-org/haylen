#include "support/TestPaths.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/Json.hpp"
#include "support/TestFiles.hpp"

namespace haylen::test {

std::map<std::string, std::filesystem::path, std::less<>> TestPaths::paths;

// The file sits next to the program and takes its name without the extension of the system, such as `haylen-tests-paths.json` for `haylen-tests.exe`.
void TestPaths::load(const char* program) {
    const std::filesystem::path executable = std::filesystem::absolute(program);
    const std::filesystem::path file = executable.parent_path() / (executable.stem().string() + "-paths.json");
    if (!std::filesystem::is_regular_file(file)) {
        throw std::runtime_error(std::format("The test program finds its files through \"{}\", which the build writes next to it, and the file is missing. Build the tests again.", file.string()));
    }

    const core::Json document = core::Json::parse(TestFiles::readText(file), nullptr, false);
    if (!document.is_object()) {
        throw std::runtime_error(std::format("The file \"{}\" that names the files of the tests is damaged. Build the tests again.", file.string()));
    }

    std::map<std::string, std::filesystem::path, std::less<>> read;
    for (const auto& [key, value] : document.items()) {
        if (!value.is_string()) {
            throw std::runtime_error(std::format("The file \"{}\" that names the files of the tests is damaged. Build the tests again.", file.string()));
        }

        read.emplace(key, std::filesystem::path(value.get<std::string>()));
    }

    paths = std::move(read);
}

std::filesystem::path TestPaths::getData() {
    return get("data");
}

std::filesystem::path TestPaths::getTestShaders() {
    return get("testShaders");
}

std::filesystem::path TestPaths::getNativeTestLibrary() {
    return get("nativeTestLibrary");
}

std::filesystem::path TestPaths::getPluginTestLibrary() {
    return get("pluginTestLibrary");
}

std::filesystem::path TestPaths::getNativeSearchFolder() {
    return get("nativeSearchFolder");
}

std::filesystem::path TestPaths::getPlayerFolder() {
    return get("playerFolder");
}

std::filesystem::path TestPaths::getShaders() {
    return get("shaders");
}

std::filesystem::path TestPaths::getHeadlessPlayerFolder() {
    return get("headlessPlayerFolder");
}

std::filesystem::path TestPaths::getGpuTestOutput() {
    return get("gpuTestOutput");
}

std::filesystem::path TestPaths::getGltfTestOutput() {
    return get("gltfTestOutput");
}

std::filesystem::path TestPaths::getDocs() {
    return get("docs");
}

std::filesystem::path TestPaths::getBuildTree() {
    return get("buildTree");
}

std::vector<std::filesystem::path> TestPaths::getMachineFolders() {
    return {get("sourceTree"), getBuildTree(), get("cpmCache"), get("packageCache")};
}

std::filesystem::path TestPaths::get(std::string_view key) {
    const auto found = paths.find(key);
    if (found == paths.end()) {
        throw std::runtime_error(std::format("The build names no path \"{}\" for this test program. Build the tests again with the tree that holds it.", key));
    }

    return found->second;
}

} // namespace haylen::test
