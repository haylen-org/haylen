// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `0ffbdded418f0bc4c998e82c6af84c44f3c4b1e2d3dfa38f4b553fb8be5bdf02`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenIo.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/io/PackageClient.hpp"

namespace haylen::io {

// The client of the service `haylen.io.Mounts`, which calls the table of its provider. The packages that plugins mount over the package of the app, such as a mod or the content that a user made, each one a package that the plugin writes or a folder or a zip file of the disk, whose files cover the files of the same paths in the package of the app and in the packages mounted before them. A mount covers the files that the app reads after it, so an asset that already loaded keeps what it read.
class MountsClient final {
  public:
    static constexpr std::string_view kName = "haylen.io.Mounts";

    MountsClient() = default;
    explicit MountsClient(HaylenObject object) noexcept : table(static_cast<const HaylenIoMountsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, PackageClient package, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), package.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    HaylenHandle addPath(std::string_view path, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addPath(self, haylen::core::ContractValues::toC(path), owner, &result, failure.getError());
        failure.check(code, kName, "addPath");
        return result;
    }

    void remove(HaylenHandle mount) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, mount, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenIoMountsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::io
