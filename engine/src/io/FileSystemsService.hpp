#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/io/FileSystemsProvider.hpp"
#include "haylen/io/PackageClient.hpp"
#include "io/MountEntries.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::io {

class MountedPackage;

// The provider of `haylen.io.FileSystems`, which mounts the file systems of plugins by scheme on the package that an engine plays. A file system ends once it is removed or its owner ends, and every file system ends with the service.
class FileSystemsService final : public FileSystemsProvider {
  public:
    FileSystemsService(MountedPackage& target, const core::LifetimesService& owners);

    [[nodiscard]] HaylenHandle add(std::string_view scheme, PackageClient files, HaylenOwner owner) override;
    void remove(HaylenHandle fileSystem) override;

  private:
    MountedPackage& package;
    const core::LifetimesService& lifetimes;
    MountEntries entries;
};

} // namespace haylen::io
