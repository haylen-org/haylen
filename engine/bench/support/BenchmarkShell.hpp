#pragma once

#include <string_view>

namespace haylen::bench {

// The program that the test app of a device runs for a benchmark, on Android for a benchmark that draws and on iOS and tvOS for every benchmark. It writes the rows of the benchmark into `benchmark-results.jsonl` and its exit status into `benchmark-status` in the folder that the app keeps its results in, which `haylen engine bench` copies back from the device as it copies the results of the GPU tests, since the system tells no one the status of an app of Android, after it removed what an earlier run left there. The program runs in the folder of the data that the app carries, the folder of the reference images of the GPU tests, so a relative path of its arguments, such as the package of the Lua benchmark that the app of an iOS or tvOS device carries, names a file of the app.
class BenchmarkShell final {
  public:
    static constexpr std::string_view kResults = "benchmark-results.jsonl";
    static constexpr std::string_view kStatus = "benchmark-status";

    BenchmarkShell() = delete;

    static int run(int argc, char** argv);
};

} // namespace haylen::bench
