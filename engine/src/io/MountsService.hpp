#pragma once

#include <memory>
#include <string_view>

#include "core/OwnedEntries.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/io/MountsProvider.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/PackageClient.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::io {

class MountedPackage;

// The provider of `haylen.io.Mounts`, which mounts the packages of plugins over the package of the app that an engine plays. A mount ends once it is removed or its owner ends, and every mount ends with the service.
class MountsService final : public MountsProvider {
  public:
    MountsService(MountedPackage& target, const core::LifetimesService& owners);

    [[nodiscard]] HaylenHandle add(std::string_view name, PackageClient files, HaylenOwner owner) override;
    [[nodiscard]] HaylenHandle addPath(std::string_view path, HaylenOwner owner) override;
    void remove(HaylenHandle mount) override;

  private:
    MountedPackage& package;
    const core::LifetimesService& lifetimes;
    core::OwnedEntries<std::shared_ptr<const Package>> entries;
};

} // namespace haylen::io
