#include "support/TestShaders.hpp"

#include "gpu/android/GpuTestActivity.hpp"

namespace haylen::test {

// The app copies the shader packages of 3D of the build from its assets into the folder `shaders/haylen-shaders` of its files.
std::filesystem::path TestShaders::getFolder() {
    return GpuTestActivity::getFilesDirectory() / "shaders";
}

} // namespace haylen::test
