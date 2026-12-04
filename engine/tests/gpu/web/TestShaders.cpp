#include "support/TestShaders.hpp"

namespace haylen::test {

// The page preloads the shader packages of 3D of the build into the folder `/shaders/haylen-shaders` of its files.
std::filesystem::path TestShaders::getFolder() {
    return "/shaders";
}

} // namespace haylen::test
