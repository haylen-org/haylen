#include "io/ContractPackage.hpp"

#include <utility>

#include "io/ContractPackageReader.hpp"
#include "platform/BoundaryGuard.hpp"

namespace haylen::io {

ContractPackage::ContractPackage(PackageClient files, std::string label) noexcept : client(files), name(std::move(label)) {}

ContractPackage::~ContractPackage() {
    client.release();
}

bool ContractPackage::exists(std::string_view path) const {
    return client.exists(path);
}

std::uint64_t ContractPackage::getFileSize(std::string_view path) const {
    return client.getSize(path);
}

std::unique_ptr<PackageReader> ContractPackage::openReader(std::string_view path) const {
    return std::make_unique<ContractPackageReader>(client.open(path));
}

std::vector<std::string> ContractPackage::list(std::string_view directory) const {
    std::vector<std::string> files;
    client.list(directory, HaylenSink{.write = &ContractPackage::collect, .user = &files});
    return files;
}

void ContractPackage::collect(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const PackageClient::File file = PackageClient::File::fromC(*static_cast<const HaylenIoPackageFile*>(item));
        static_cast<std::vector<std::string>*>(user)->emplace_back(file.path);
    });
    // clang-format on
}

} // namespace haylen::io
