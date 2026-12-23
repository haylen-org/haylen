#include "TestPortUserData.hpp"

#include <filesystem>

namespace haylen::platform {

std::string TestPortUserData::findFolder(std::string_view identifier, std::string_view name) {
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "haylen-test-port" / std::string(identifier) / std::string(name);
    const std::u8string path = folder.u8string();
    return {path.begin(), path.end()};
}

std::string_view TestPortUserData::getDirectory(std::string_view identifier) {
    directory = findFolder(identifier, "data");
    return directory;
}

std::string_view TestPortUserData::getCacheDirectory(std::string_view identifier) {
    cacheDirectory = findFolder(identifier, "cache");
    return cacheDirectory;
}

void TestPortUserData::persist() {}

std::string_view TestPortUserData::getRefusal() noexcept {
    return {};
}

} // namespace haylen::platform
