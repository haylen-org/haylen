#include "support/AudioFiles.hpp"

#include <filesystem>

#include "support/TestFiles.hpp"
#include "support/TestPaths.hpp"

namespace haylen::test {

std::vector<std::uint8_t> AudioFiles::read(std::string_view name) {
    return TestFiles::read(TestPaths::getData() / "audio" / name);
}

} // namespace haylen::test
