#include "gpu/support/GpuTestFiles.hpp"

namespace haylen::test {

// The page preloads the reference images into the folder `/gpu` of its files and reads the images of the scenes that differ from `/gpu-test-output` as the runtime exits.
std::filesystem::path GpuTestFiles::getReferencesDirectory() {
    return "/gpu";
}

std::filesystem::path GpuTestFiles::getOutputDirectory() {
    return "/gpu-test-output";
}

} // namespace haylen::test
