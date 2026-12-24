#include "runtime/NoticesService.hpp"

#include <string>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractFailure.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::platform {

NoticesService::NoticesService(Open opener) : open(std::move(opener)) {}

void NoticesService::setFolder(const std::filesystem::path& folder) {
    std::shared_ptr<io::Package> opened = io::Package::openDirectory(folder);
    const std::scoped_lock lock(mutex);
    files = std::move(opened);
}

void NoticesService::read(std::string_view file, HaylenCallback contents) {
    const core::ContractCallback held(contents);
    const auto text = core::Result<std::string>::attempt([&] { return getFiles()->readText(file); });
    const core::ContractFailure failure = core::ContractFailure::of(text);
    held.invoke(NoticesClient::Contents::toC({.text = text.isOk() ? std::string_view(text.getValue()) : std::string_view(), .code = failure.code, .message = failure.message}).header);
}

std::shared_ptr<io::Package> NoticesService::getFiles() {
    const std::scoped_lock lock(mutex);
    if (files == nullptr) {
        files = open();
    }

    return files;
}

} // namespace haylen::platform
