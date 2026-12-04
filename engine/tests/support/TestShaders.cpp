#include "support/TestShaders.hpp"

#include "support/TestPaths.hpp"

namespace haylen::test {

std::filesystem::path TestShaders::getFolder() {
    return TestPaths::getShaders();
}

} // namespace haylen::test
