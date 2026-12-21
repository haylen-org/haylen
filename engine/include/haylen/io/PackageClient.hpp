// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `1452e0cd822f9524b92bd01643f703d7babe90c1a874f77316aa788840835658`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenIo.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::io {

// The client of the interface `haylen.io.Package`, which calls the table of its provider. The files of a package, such as a package that a plugin mounts over the package of the app, which every thread lists and opens by their paths relative to the root of the package, with forward slashes. The engine lets the package go once with `release`, and no call reaches it after that.
class PackageClient final {
  public:
    // A file of a package that a listing writes.
    struct File {
        std::string_view path{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenIoPackageFile toC(const File& value) noexcept {
            HaylenIoPackageFile result{};
            result.header.type = HAYLEN_IO_PACKAGE_FILE_TYPE;
            result.header.next = value.next;
            result.path = core::ContractValues::toC(value.path);
            return result;
        }
        [[nodiscard]] static File fromC(const HaylenIoPackageFile& value) noexcept {
            File result;
            result.path = core::ContractValues::fromC(value.path);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.io.Package";

    PackageClient() = default;
    explicit PackageClient(HaylenObject object) noexcept : table(static_cast<const HaylenIoPackageTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void list(std::string_view directory, HaylenSink files) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->list(self, core::ContractValues::toC(directory), files, failure.getError());
        failure.check(code, kName, "list");
    }

    [[nodiscard]] bool exists(std::string_view path) const {
        bool result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->exists(self, core::ContractValues::toC(path), &result, failure.getError());
        failure.check(code, kName, "exists");
        return result;
    }

    [[nodiscard]] std::uint64_t getSize(std::string_view path) const {
        uint64_t result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->getSize(self, core::ContractValues::toC(path), &result, failure.getError());
        failure.check(code, kName, "getSize");
        return result;
    }

    [[nodiscard]] PackageReaderClient open(std::string_view path) const {
        HaylenObject result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, core::ContractValues::toC(path), &result, failure.getError());
        failure.check(code, kName, "open");
        return PackageReaderClient(result);
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenIoPackageTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::io
