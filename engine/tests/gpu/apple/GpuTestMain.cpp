#include "gpu/apple/GpuTestApp.hpp"
#include "gpu/support/GpuTestProgram.hpp"

// Entry point of the GPU test app of iOS and tvOS devices.
int main(int argc, char* argv[]) {
    return haylen::test::GpuTestApp::run(argc, argv, &haylen::test::GpuTestProgram::run);
}
