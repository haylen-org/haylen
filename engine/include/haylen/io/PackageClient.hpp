// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `5b38158e437d6f8267d446bfab89ff62fc761302f0e0c65adaf359ac1eb65db5`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenIo.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::io {

// The client of the interface `haylen.io.Package`, which calls the table of its provider. The files of a package, such as a package that a plugin mounts over the package of the app, which every thread lists and opens by their paths relative to the root of the package, with forward slashes, or the files of a file system that a plugin mounts by scheme, which every thread opens by their addresses, such as `content://media/external/images/12`. The engine lets the package go once with `release`, and no call reaches it after that.
class PackageClient final {
  public:
    // A file of a package that a listing writes.
    struct File {
        static constexpr std::uint64_t kType = HAYLEN_IO_PACKAGE_FILE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.io.Package.File";

        std::string_view path{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenIoPackageFile toC(const File& value) noexcept {
            HaylenIoPackageFile result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.path = haylen::core::ContractValues::toC(value.path);
            return result;
        }
        [[nodiscard]] static File fromC(const HaylenIoPackageFile& value) noexcept {
            File result;
            result.path = haylen::core::ContractValues::fromC(value.path);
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

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->list == nullptr) {
            return "the function \"list\"";
        }
        if (table->exists == nullptr) {
            return "the function \"exists\"";
        }
        if (table->getSize == nullptr) {
            return "the function \"getSize\"";
        }
        if (table->open == nullptr) {
            return "the function \"open\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    void list(std::string_view directory, HaylenSink files) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->list(self, haylen::core::ContractValues::toC(directory), files, failure.getError());
        failure.check(code, kName, "list");
    }

    [[nodiscard]] bool exists(std::string_view path) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->exists(self, haylen::core::ContractValues::toC(path), &result, failure.getError());
        failure.check(code, kName, "exists");
        return result;
    }

    [[nodiscard]] std::uint64_t getSize(std::string_view path) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getSize(self, haylen::core::ContractValues::toC(path), &result, failure.getError());
        failure.check(code, kName, "getSize");
        return result;
    }

    [[nodiscard]] PackageReaderClient open(std::string_view path) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, haylen::core::ContractValues::toC(path), &result, failure.getError());
        failure.check(code, kName, "open");
        failure.requireWhole<PackageReaderClient>(result, kName, "open");
        return PackageReaderClient(result);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenIoPackageTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::io
