#include "support/BenchmarkShaders.hpp"

#include "support/TestShaders.hpp"

namespace haylen::bench {

// The test app copies the shader packages of 3D from its assets on Android and carries them in its resources on Apple devices.
std::optional<std::filesystem::path> BenchmarkShaders::find() {
    return test::TestShaders::getFolder();
}

} // namespace haylen::bench
