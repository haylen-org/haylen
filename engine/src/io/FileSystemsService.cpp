#include "io/FileSystemsService.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Owners.hpp"
#include "io/ContractPackage.hpp"
#include "io/MountedPackage.hpp"

namespace haylen::io {

FileSystemsService::FileSystemsService(MountedPackage& target, const core::Owners& value) : package(target), owners(value), entries([&target](const std::shared_ptr<const Package>& fileSystem) { target.unmountFileSystem(*fileSystem); }) {}

HaylenHandle FileSystemsService::add(std::string_view scheme, std::string_view name, PackageClient files, HaylenOwner owner) {
    if (name.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The file system of the scheme \"{}\" needs a name, such as the id of the plugin that mounts it, which another one that asks for the scheme reads.", scheme));
    }

    try {
        package.checkScheme(scheme);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    // The engine takes the file system only once the mount cannot fail, so a refused one stays with its plugin.
    const core::Lifetime lifetime = owners.toLifetime(owner);
    auto fileSystem = std::make_shared<const ContractPackage>(files, std::string(name));
    package.mountFileSystem(std::string(scheme), fileSystem);
    return entries.add(std::move(fileSystem), lifetime);
}

void FileSystemsService::remove(HaylenHandle fileSystem) {
    entries.remove(fileSystem, std::format("The file system {}", fileSystem));
}

} // namespace haylen::io
