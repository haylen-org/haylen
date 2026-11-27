#pragma once

namespace haylen::test {

// The start of a test program on a machine, which reads the paths that the build wrote next to it before GoogleTest runs the tests.
class TestProgram final {
  public:
    TestProgram() = delete;

    [[nodiscard]] static int run(int argc, char** argv);
};

} // namespace haylen::test
