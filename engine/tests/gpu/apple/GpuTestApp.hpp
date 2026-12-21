#pragma once

namespace haylen::test {

// Runs the program of the test app of an iOS or tvOS device, the GPU tests or a benchmark, since a device starts no plain executable. The program runs once the scene of the app is active, because Metal takes no work from an app in the background, with the arguments that the app was launched with, and the app quits with its status.
class GpuTestApp final {
  public:
    // The program that the app runs, which takes the arguments of a `main` function and returns the status of the app.
    using Program = int (*)(int argc, char** argv);

    GpuTestApp() = delete;

    static int run(int argc, char* argv[], Program start);
    [[noreturn]] static void runProgram();

  private:
    static inline int argumentCount = 0;
    static inline char** arguments = nullptr;
    static inline Program program = nullptr;
};

} // namespace haylen::test
