#include "runtime/UserDataService.hpp"

#include <utility>

namespace haylen::platform {

UserDataService::UserDataService(Functions value) : functions(std::move(value)) {}

void UserDataService::assign(std::string& text, const std::filesystem::path& path) {
    const std::u8string written = path.u8string();
    text.assign(written.begin(), written.end());
}

std::string_view UserDataService::getDirectory(std::string_view identifier) {
    assign(directory, functions.directory(identifier));
    return directory;
}

std::string_view UserDataService::getCacheDirectory(std::string_view identifier) {
    assign(cacheDirectory, functions.cacheDirectory ? functions.cacheDirectory(identifier) : std::filesystem::path());
    return cacheDirectory;
}

void UserDataService::persist() {
    if (functions.persist) {
        functions.persist();
    }
}

std::string_view UserDataService::getRefusal() {
    refusal = functions.refusal ? functions.refusal() : std::string();
    return refusal;
}

} // namespace haylen::platform
