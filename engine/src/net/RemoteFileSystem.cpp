#include "net/RemoteFileSystem.hpp"

#include <format>
#include <string>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/net/RemoteFiles.hpp"
#include "io/LentPackageReader.hpp"

namespace haylen::net {

RemoteFileSystem::RemoteFileSystem(std::shared_ptr<RemoteFiles> value) noexcept : remote(std::move(value)) {}

// The receiver owns the file system from here on and ends it with `release`.
io::PackageClient RemoteFileSystem::lend(std::shared_ptr<RemoteFiles> files) {
    auto* lent = new RemoteFileSystem(std::move(files));
    return lent->getClient();
}

// A server lists no folders, so the file system writes no file.
void RemoteFileSystem::list(std::string_view, HaylenSink) {}

bool RemoteFileSystem::exists(std::string_view path) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::format("Whether the file \"{}\" exists is known only once it opens, so load it with an asynchronous function, such as \"assets.loadAsync\", which fails when the server does not have it.", path));
}

std::uint64_t RemoteFileSystem::getSize(std::string_view path) {
    return openFile(path)->getSize();
}

io::PackageReaderClient RemoteFileSystem::open(std::string_view path) {
    return io::LentPackageReader::lend(openFile(path));
}

// A file whose server has not answered where opens cannot wait crosses the contract as its result `waiting`.
std::shared_ptr<RemoteFile> RemoteFileSystem::openFile(std::string_view path) const {
    try {
        return remote->open(std::string(path), {});
    } catch (const io::PackageReader::Waiting& waiting) {
        throw core::ContractError(HAYLEN_RESULT_WAITING, waiting.what());
    }
}

void RemoteFileSystem::release() noexcept {
    delete this;
}

} // namespace haylen::net
