#include "gpu/support/GpuTestProgram.hpp"

#include <gtest/gtest.h>

#include <filesystem>

#include "gpu/support/GpuTestFiles.hpp"

namespace haylen::test {

// The files of a test app outlive its runs until it is uninstalled, so the results of an earlier run go first.
int GpuTestProgram::run(int argc, char** argv) {
    const std::filesystem::path output = GpuTestFiles::getOutputDirectory();
    std::filesystem::remove_all(output);

    GTEST_FLAG_SET(output, "xml:" + (output / "results.xml").string());
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

} // namespace haylen::test
