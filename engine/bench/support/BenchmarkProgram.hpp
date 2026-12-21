#pragma once

namespace haylen::bench {

// The program of one benchmark, whose `run` the source of each benchmark defines, as an app defines `core::Application::create`. A benchmark of a machine, a simulator or `adb shell` runs it from its `main` function, and the test app of a device runs it as its program, so every place runs the same benchmark with the arguments of a `main` function.
class BenchmarkProgram final {
  public:
    BenchmarkProgram() = delete;

    static int run(int argc, char** argv);
};

} // namespace haylen::bench
