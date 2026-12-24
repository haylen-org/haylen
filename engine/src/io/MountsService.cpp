#include "io/MountsService.hpp"

#include <filesystem>
#include <format>
#include <memory>
#include <string>
#include <system_error>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"
#include "io/ContractPackage.hpp"
#include "io/MountedPackage.hpp"

namespace haylen::io {

MountsService::MountsService(MountedPackage& target, const core::LifetimesService& owners) : package(target), lifetimes(owners), entries([&target](const std::shared_ptr<const Package>& layer) { target.unmount(*layer); }) {}

HaylenHandle MountsService::add(std::string_view name, PackageClient files, HaylenOwner owner) {
    if (name.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A mounted package needs a name, which messages about its files name, such as \"castle-mod\".");
    }

    if (!files.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The mounted package \"{}\" needs the object that holds its files.", name));
    }

    const core::Lifetime lifetime = lifetimes.toLifetime(owner);
    auto layer = std::make_shared<const ContractPackage>(files, std::string(name));
    package.mount(layer);
    return entries.add(std::move(layer), lifetime);
}

HaylenHandle MountsService::addPath(std::string_view path, HaylenOwner owner) {
    const std::filesystem::path place(std::u8string(path.begin(), path.end()));
    if (!place.is_absolute()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The path \"{}\" of a mounted package is not absolute. Name the whole path of its folder or of its zip file.", path));
    }

    std::error_code error;
    if (!std::filesystem::exists(place, error)) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("No package is at \"{}\". Mount a folder or a zip file with the files of a package, such as \"content/textures/hero.png\".", path));
    }

    const core::Lifetime lifetime = lifetimes.toLifetime(owner);
    std::shared_ptr<const Package> layer = Package::openForeign(place);
    package.mount(layer);
    return entries.add(std::move(layer), lifetime);
}

void MountsService::remove(HaylenHandle mount) {
    entries.remove(mount, std::format("The mount {} of a package", mount));
}

} // namespace haylen::io
