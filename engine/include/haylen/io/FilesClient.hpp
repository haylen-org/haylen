// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `1b79130ffb895926566612a8701e89b5dedffac4396fb13c2b364ac0a984e698`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenIo.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/io/PackageClient.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::io {

// The client of the service `haylen.io.Files`, which calls the table of its provider. The files of the app that plays, with the packages that plugins mount over it and the file systems of each scheme, which plugins and language runtimes read in ranges from any thread, so a file of any size streams in bounded memory, such as the bank of a sound engine or the next source of a language. The content of a protected release arrives as it was before the release protected it.
class FilesClient final {
  public:
    static constexpr std::string_view kName = "haylen.io.Files";

    FilesClient() = default;
    explicit FilesClient(HaylenObject object) noexcept : table(static_cast<const HaylenIoFilesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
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

    void list(std::string_view folder, HaylenSink files) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->list(self, haylen::core::ContractValues::toC(folder), files, failure.getError());
        failure.check(code, kName, "list");
    }

    [[nodiscard]] PackageClient getPackage() const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getPackage(self, &result, failure.getError());
        failure.check(code, kName, "getPackage");
        failure.requireWholeBorrowed<PackageClient>(result, kName, "getPackage");
        return PackageClient(result);
    }

  private:
    const HaylenIoFilesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::io
