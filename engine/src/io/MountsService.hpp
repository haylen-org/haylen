#pragma once

#include <map>
#include <memory>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/io/MountsProvider.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/PackageClient.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::io {

class MountedPackage;

// The provider of `haylen.io.Mounts`, which mounts the packages of plugins over the package of the app that an engine plays. A mount ends once it is removed or its owner ends.
class MountsService final : public MountsProvider {
  public:
    MountsService(MountedPackage& target, const core::LifetimesService& owners) noexcept : package(target), lifetimes(owners) {}
    ~MountsService() override;

    [[nodiscard]] HaylenHandle add(std::string_view name, PackageClient files, HaylenOwner owner) override;
    void remove(HaylenHandle mount) override;

  private:
    struct Mount {
        std::shared_ptr<const Package> layer;
        core::Connection ending;
    };

    void unmount(HaylenHandle mount);

    MountedPackage& package;
    const core::LifetimesService& lifetimes;
    std::map<HaylenHandle, Mount> mounts;
    HaylenHandle next = 1;
};

} // namespace haylen::io
