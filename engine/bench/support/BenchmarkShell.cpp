#include "support/BenchmarkShell.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include "gpu/support/GpuTestFiles.hpp"
#include "support/BenchmarkProgram.hpp"
#include "support/BenchmarkTable.hpp"

namespace haylen::bench {

// The files of a test app outlive its runs until it is uninstalled, so the results of an earlier run go first.
int BenchmarkShell::run(int argc, char** argv) {
    const std::filesystem::path output = test::GpuTestFiles::getOutputDirectory();
    std::filesystem::remove_all(output);
    std::filesystem::create_directories(output);

    const std::string results = (output / kResults).string();
    setenv(BenchmarkTable::kResultsVariable.data(), results.c_str(), 1);
    std::filesystem::current_path(test::GpuTestFiles::getReferencesDirectory().parent_path());
    const int status = BenchmarkProgram::run(argc, argv);

    // A status that does not reach its file leaves the tooling a run that ended before it finished, which the output names.
    const std::filesystem::path written = output / kStatus;
    std::ofstream file(written);
    if (!(file << status << '\n')) {
        std::fprintf(stderr, "The benchmark could not write its exit status into \"%s\".\n", written.c_str());
    }

    return status;
}

} // namespace haylen::bench
