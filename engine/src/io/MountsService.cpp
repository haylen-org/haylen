#include "io/MountsService.hpp"

#include <format>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"
#include "io/ContractPackage.hpp"
#include "io/MountedPackage.hpp"

namespace haylen::io {

// Every mount ends with the service, which goes after the plugins of the engine, so the packages that the plugins of the process mounted for the whole engine are released while those plugins live, and the end of an owner that outlives the engine never reaches the service after it.
MountsService::~MountsService() {
    for (auto& entry : mounts) {
        entry.second.ending.disconnect();
        package.unmount(*entry.second.layer);
    }
}

HaylenHandle MountsService::add(std::string_view name, PackageClient files, HaylenOwner owner) {
    if (name.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A mounted package needs a name, which messages about its files name, such as \"castle-mod\".");
    }

    if (!files.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The mounted package \"{}\" needs the object that holds its files.", name));
    }

    const core::Lifetime lifetime = lifetimes.toLifetime(owner);
    const HaylenHandle handle = next++;
    auto layer = std::make_shared<const ContractPackage>(files, std::string(name));
    package.mount(layer);

    // clang-format off
    core::Connection ending = lifetime.onEnd([this, handle] {
        unmount(handle);
    });
    // clang-format on

    mounts.emplace(handle, Mount{.layer = std::move(layer), .ending = std::move(ending)});
    return handle;
}

void MountsService::remove(HaylenHandle mount) {
    const auto found = mounts.find(mount);
    if (found == mounts.end()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The mount {} of a package was removed or its owner ended.", mount));
    }

    found->second.ending.disconnect();
    unmount(mount);
}

void MountsService::unmount(HaylenHandle mount) {
    const auto found = mounts.find(mount);
    if (found == mounts.end()) {
        return;
    }

    package.unmount(*found->second.layer);
    mounts.erase(found);
}

} // namespace haylen::io
