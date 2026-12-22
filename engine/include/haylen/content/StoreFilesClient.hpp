// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `19f32a7d0e59655e0157c6db33e69531d43bd27be22f78590de3081d4a02106b`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContent.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::content {

// The client of the interface `haylen.content.StoreFiles`, which calls the table of its provider. The files of the local content store of one app by their names, which use `/` between folders, such as the files that a port keeps in a storage of its device. Reads of ranges may run on several threads at once, and the store makes every other call from one thread at a time. A call fails with `denied` when the device refuses the access, with `outOfMemory` when the device has no room left for the bytes and with `failed` when a file does not read or write. The content manager lets the files go once with `release`, and no call reaches them after that.
class StoreFilesClient final {
  public:
    // The name of a file that a listing writes.
    struct Name {
        std::string_view name{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenContentStoreFilesName toC(const Name& value) noexcept {
            HaylenContentStoreFilesName result{};
            result.header.type = HAYLEN_CONTENT_STORE_FILES_NAME_TYPE;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            return result;
        }
        [[nodiscard]] static Name fromC(const HaylenContentStoreFilesName& value) noexcept {
            Name result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.content.StoreFiles";

    StoreFilesClient() = default;
    explicit StoreFilesClient(HaylenObject object) noexcept : table(static_cast<const HaylenContentStoreFilesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] bool exists(std::string_view name) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->exists(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "exists");
        return result;
    }

    [[nodiscard]] std::uint64_t getSize(std::string_view name) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getSize(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "getSize");
        return result;
    }

    void readRange(std::string_view name, std::uint64_t offset, varn_dataview* target) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readRange(self, haylen::core::ContractValues::toC(name), offset, target, failure.getError());
        failure.check(code, kName, "readRange");
    }

    void write(std::string_view name, std::span<const std::byte> data) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->write(self, haylen::core::ContractValues::toC(name), haylen::core::ContractValues::toC(data), failure.getError());
        failure.check(code, kName, "write");
    }

    [[nodiscard]] std::uint64_t append(std::string_view name, std::span<const std::byte> data) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->append(self, haylen::core::ContractValues::toC(name), haylen::core::ContractValues::toC(data), &result, failure.getError());
        failure.check(code, kName, "append");
        return result;
    }

    void sync(std::string_view name) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->sync(self, haylen::core::ContractValues::toC(name), failure.getError());
        failure.check(code, kName, "sync");
    }

    void truncate(std::string_view name, std::uint64_t size) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->truncate(self, haylen::core::ContractValues::toC(name), size, failure.getError());
        failure.check(code, kName, "truncate");
    }

    void remove(std::string_view name) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, haylen::core::ContractValues::toC(name), failure.getError());
        failure.check(code, kName, "remove");
    }

    void list(std::string_view folder, HaylenSink names) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->list(self, haylen::core::ContractValues::toC(folder), names, failure.getError());
        failure.check(code, kName, "list");
    }

    [[nodiscard]] std::uint64_t getAvailableSpace() const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getAvailableSpace(self, &result, failure.getError());
        failure.check(code, kName, "getAvailableSpace");
        return result;
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenContentStoreFilesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::content
