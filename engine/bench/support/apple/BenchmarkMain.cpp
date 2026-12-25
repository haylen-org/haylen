#include "gpu/apple/GpuTestApp.hpp"
#include "support/BenchmarkShell.hpp"

// Entry point of a benchmark in the test app of an iOS or tvOS device.
int main(int argc, char* argv[]) {
    return haylen::test::GpuTestApp::run(argc, argv, &haylen::bench::BenchmarkShell::run);
}
