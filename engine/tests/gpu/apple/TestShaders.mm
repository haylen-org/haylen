#include "support/TestShaders.hpp"

#import <Foundation/Foundation.h>

namespace haylen::test {

// The test app carries the shader packages of 3D of the build in the folder `shaders/haylen-shaders` of its resources.
std::filesystem::path TestShaders::getFolder() {
    return std::filesystem::path(NSBundle.mainBundle.resourcePath.fileSystemRepresentation) / "shaders";
}

} // namespace haylen::test
