#pragma once

namespace haylen::test {

// The start of a test program on a machine, which reads the paths that the build wrote next to it before GoogleTest runs the tests, and writes their results as XML into the folder that the variable `HAYLEN_TEST_RESULTS` names.
class TestProgram final {
  public:
    TestProgram() = delete;

    [[nodiscard]] static int run(int argc, char** argv);

  private:
    static void writeResults();
};

} // namespace haylen::test
