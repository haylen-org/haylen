#include "gpu/support/GpuTestFiles.hpp"

#include "support/TestPaths.hpp"

namespace haylen::test {

std::filesystem::path GpuTestFiles::getReferencesDirectory() {
    return TestPaths::getData() / "gpu";
}

std::filesystem::path GpuTestFiles::getOutputDirectory() {
    return TestPaths::getGpuTestOutput();
}

} // namespace haylen::test
