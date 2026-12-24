// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `104d8cd4736d0e5d962749808bab11e8d380b58438c06d74713623d6ac3e6433`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenIo.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::io {

// The client of the interface `haylen.io.PackageReader`, which calls the table of its provider. A file of the package, opened for reads in ranges from any thread, such as the video file that a decoder of the platform reads. The one who receives a reader lets it go once with `release`, and no call reaches it after that.
class PackageReaderClient final {
  public:
    static constexpr std::string_view kName = "haylen.io.PackageReader";

    PackageReaderClient() = default;
    explicit PackageReaderClient(HaylenObject object) noexcept : table(static_cast<const HaylenIoPackageReaderTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getSize == nullptr) {
            return "the function \"getSize\"";
        }
        if (table->read == nullptr) {
            return "the function \"read\"";
        }
        if (table->isWaiting == nullptr) {
            return "the function \"isWaiting\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] std::uint64_t getSize() const noexcept {
        return table->getSize(self);
    }

    [[nodiscard]] std::uint64_t read(std::uint64_t offset, varn_dataview* target) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->read(self, offset, target, &result, failure.getError());
        failure.check(code, kName, "read");
        return result;
    }

    [[nodiscard]] bool isWaiting(std::uint64_t offset) const noexcept {
        return table->isWaiting(self, offset);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenIoPackageReaderTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::io
