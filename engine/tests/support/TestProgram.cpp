#include "support/TestProgram.hpp"

#include <gtest/gtest.h>

#include <exception>
#include <iostream>

#include "support/TestPaths.hpp"

namespace haylen::test {

// A program that cannot read its paths, or the files that name its tests, runs no test and says why, since every test that reads a file would fail for that reason alone.
int TestProgram::run(int argc, char** argv) {
    try {
        TestPaths::load(argv[0]);
        ::testing::InitGoogleTest(&argc, argv);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }

    return RUN_ALL_TESTS();
}

} // namespace haylen::test

int main(int argc, char** argv) {
    return haylen::test::TestProgram::run(argc, argv);
}
