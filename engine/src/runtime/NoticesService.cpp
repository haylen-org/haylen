#include "runtime/NoticesService.hpp"

#include <exception>
#include <string>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ExceptionText.hpp"

namespace haylen::platform {

NoticesService::NoticesService(Open opener) : open(std::move(opener)) {}

void NoticesService::setFolder(const std::filesystem::path& folder) {
    std::shared_ptr<io::Package> opened = io::Package::openDirectory(folder);
    const std::scoped_lock lock(mutex);
    files = std::move(opened);
}

void NoticesService::read(std::string_view file, HaylenCallback contents) {
    const core::ContractCallback held(contents);
    std::string text;
    std::string message;
    try {
        text = getFiles()->readText(file);
    } catch (const std::exception& error) {
        message = core::ExceptionText::describe(error);
    }

    held.invoke(NoticesClient::Contents::toC({.text = text, .message = message}).header);
}

std::shared_ptr<io::Package> NoticesService::getFiles() {
    const std::scoped_lock lock(mutex);
    if (files == nullptr) {
        files = open();
    }

    return files;
}

} // namespace haylen::platform
