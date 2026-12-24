#include "io/FileSystemsService.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"
#include "io/ContractPackage.hpp"
#include "io/MountedPackage.hpp"

namespace haylen::io {

FileSystemsService::FileSystemsService(MountedPackage& target, const core::LifetimesService& owners) : package(target), lifetimes(owners), entries([&target](const std::shared_ptr<const Package>& fileSystem) { target.unmountFileSystem(*fileSystem); }) {}

HaylenHandle FileSystemsService::add(std::string_view scheme, std::string_view name, PackageClient files, HaylenOwner owner) {
    if (name.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The file system of the scheme \"{}\" needs a name, such as the id of the plugin that mounts it, which another one that asks for the scheme reads.", scheme));
    }

    if (!files.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The file system of the scheme \"{}\" needs the object that reads its files.", scheme));
    }

    try {
        package.checkScheme(scheme);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    // The engine takes the file system only once the mount cannot fail, so a refused one stays with its plugin.
    const core::Lifetime lifetime = lifetimes.toLifetime(owner);
    auto fileSystem = std::make_shared<const ContractPackage>(files, std::string(name));
    package.mountFileSystem(std::string(scheme), fileSystem);
    return entries.add(std::move(fileSystem), lifetime);
}

void FileSystemsService::remove(HaylenHandle fileSystem) {
    entries.remove(fileSystem, std::format("The file system {}", fileSystem));
}

} // namespace haylen::io
