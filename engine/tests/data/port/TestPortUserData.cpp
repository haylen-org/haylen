#include "TestPortUserData.hpp"

#include <filesystem>

namespace haylen::platform {

std::string_view TestPortUserData::getDirectory(std::string_view identifier) {
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "haylen-test-port" / std::string(identifier) / "data";
    const std::u8string path = folder.u8string();
    directory.assign(path.begin(), path.end());
    return directory;
}

void TestPortUserData::persist() {}

std::string_view TestPortUserData::getRefusal() noexcept {
    return {};
}

} // namespace haylen::platform
