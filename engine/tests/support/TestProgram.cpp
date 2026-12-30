#include "support/TestProgram.hpp"

#include <gtest/gtest.h>

#include <exception>
#include <format>
#include <iostream>
#include <random>
#include <string>

#include "support/Environment.hpp"
#include "support/TestPaths.hpp"

namespace haylen::test {

// A program that cannot read its paths, or the files that name its tests, runs no test and says why, since every test that reads a file would fail for that reason alone.
int TestProgram::run(int argc, char** argv) {
    try {
        TestPaths::load(argv[0]);
        writeResults();
        ::testing::InitGoogleTest(&argc, argv);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }

    return RUN_ALL_TESTS();
}

// A run starts a program for each suite, many of them at once, so each one draws a name of its own for its file in the folder of the run.
void TestProgram::writeResults() {
    const std::string folder = Environment::get("HAYLEN_TEST_RESULTS");
    if (folder.empty()) {
        return;
    }

    std::random_device random;
    GTEST_FLAG_SET(output, std::format("xml:{}/{:08x}{:08x}.xml", folder, random(), random()));
}

} // namespace haylen::test

int main(int argc, char** argv) {
    return haylen::test::TestProgram::run(argc, argv);
}
