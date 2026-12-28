#include "io/ContractPackage.hpp"

#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "io/ContractPackageReader.hpp"

namespace haylen::io {

ContractPackage::ContractPackage(PackageClient files, std::string label, std::optional<std::string> origin) noexcept : client(files), name(std::move(label)), location(std::move(origin)) {}

ContractPackage::~ContractPackage() {
    client.release();
}

bool ContractPackage::exists(std::string_view path) const {
    return client.exists(path);
}

std::uint64_t ContractPackage::getFileSize(std::string_view path) const {
    try {
        return client.getSize(path);
    } catch (const core::ContractError& failure) {
        throwWaiting(failure);
        throw;
    }
}

std::unique_ptr<PackageReader> ContractPackage::openReader(std::string_view path) const {
    try {
        return std::make_unique<ContractPackageReader>(client.open(path));
    } catch (const core::ContractError& failure) {
        throwWaiting(failure);
        throw;
    }
}

// A file system that cannot wait for the answer of its source answers `waiting`, which becomes the failure of a read at the start of the file, so the caller opens it again in a later frame.
void ContractPackage::throwWaiting(const core::ContractError& failure) {
    if (failure.getResult() == HAYLEN_RESULT_WAITING) {
        throw PackageReader::Waiting(failure.what(), 0);
    }
}

std::vector<std::string> ContractPackage::list(std::string_view directory) const {
    std::vector<std::string> files;
    client.list(directory, HaylenSink{.write = &ContractPackage::collect, .user = &files});
    return files;
}

void ContractPackage::collect(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const PackageClient::File file = core::ContractStruct::read<PackageClient::File>(item);
        static_cast<std::vector<std::string>*>(user)->emplace_back(file.path);
    });
    // clang-format on
}

} // namespace haylen::io
