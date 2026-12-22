#include "runtime/SharedContainerService.hpp"

#include <stdexcept>
#include <system_error>
#include <utility>

#include "storage/AppGroup.hpp"
#include "storage/ContractRefusal.hpp"

namespace haylen::platform {

SharedContainerService::SharedContainerService(Find find) : findFolder(std::move(find)) {}

std::string_view SharedContainerService::getFolder(std::string_view group) {
    storage::ContractRefusal::run([group] { storage::AppGroup::check(group); });

    const std::filesystem::path path = findFolder(group);
    std::error_code error;
    std::filesystem::create_directories(path, error);
    if (error) {
        throw std::runtime_error("The folder of the app group \"" + std::string(group) + "\" could not be created, and the file system reported \"" + error.message() + "\".");
    }

    const std::u8string text = path.u8string();
    folder.assign(text.begin(), text.end());
    return folder;
}

} // namespace haylen::platform
