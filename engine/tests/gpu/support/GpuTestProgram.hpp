#pragma once

namespace haylen::test {

// The program of the GPU tests that the test apps of Android and of Apple devices run: it runs every test with the arguments of GoogleTest and writes the results as `results.xml` in the folder of the images of the scenes that differ, after it removed what an earlier run left there.
class GpuTestProgram final {
  public:
    GpuTestProgram() = delete;

    static int run(int argc, char** argv);
};

} // namespace haylen::test
