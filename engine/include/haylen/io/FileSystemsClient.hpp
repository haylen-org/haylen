// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `ac87914c8c6ff284abe4bd27e072e9def9a356bf6c9bc4c6520396eb1d49603f`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenIo.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/io/PackageClient.hpp"

namespace haylen::io {

// The client of the service `haylen.io.FileSystems`, which calls the table of its provider. The file systems that plugins mount by scheme, each of which reads the files of the addresses of its scheme, as the engine reads `http`, `https` and, for the files that the app keeps, `storage`, such as a file that the person picked on Android by its `content://` address, a file of Apple platforms that a security-scoped URL opens or a file handle of the browser. An asset and every read of the files of the app take such an address in place of a path, and the engine hands the address to the file system as it is, which streams its bytes without a copy of the whole file.
class FileSystemsClient final {
  public:
    static constexpr std::string_view kName = "haylen.io.FileSystems";

    FileSystemsClient() = default;
    explicit FileSystemsClient(HaylenObject object) noexcept : table(static_cast<const HaylenIoFileSystemsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view scheme, std::string_view name, PackageClient fileSystem, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(scheme), haylen::core::ContractValues::toC(name), fileSystem.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle fileSystem) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, fileSystem, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenIoFileSystemsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::io
