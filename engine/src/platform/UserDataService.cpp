#include "platform/UserDataService.hpp"

#include <utility>

namespace haylen::platform {

UserDataService::UserDataService(Find find, Persist persist, Refuse refuse) : findDirectory(std::move(find)), persistData(std::move(persist)), readRefusal(std::move(refuse)) {}

std::string_view UserDataService::getDirectory(std::string_view identifier) {
    const std::u8string path = findDirectory(identifier).u8string();
    directory.assign(path.begin(), path.end());
    return directory;
}

void UserDataService::persist() {
    if (persistData) {
        persistData();
    }
}

std::string_view UserDataService::getRefusal() {
    refusal = readRefusal ? readRefusal() : std::string();
    return refusal;
}

} // namespace haylen::platform
