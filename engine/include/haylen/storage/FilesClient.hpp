// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `44f35adfb3b68dadb18f1d921b23c2b29527d124df85c0e0069f2bae6272a794`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenStorage.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::storage {

// The client of the service `haylen.storage.Files`, which calls the table of its provider. The files that the app keeps for the person, private to the app and written whole, so a crash leaves the old file or the new one. The calls run one at a time on the I/O pool, in the order they were made, and answer through their callbacks on the frame thread. Paths are relative to the storage folder, with forward slashes.
class FilesClient final {
  public:
    // The answer of a read.
    struct Content {
        static constexpr std::uint64_t kType = HAYLEN_STORAGE_FILES_CONTENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.storage.Files.Content";

        bool found{};
        std::span<const std::byte> bytes{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageFilesContent toC(const Content& value) noexcept {
            HaylenStorageFilesContent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.found = value.found;
            result.bytes = haylen::core::ContractValues::toC(value.bytes);
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Content fromC(const HaylenStorageFilesContent& value) noexcept {
            Content result;
            result.found = value.found;
            result.bytes = haylen::core::ContractValues::fromC(value.bytes);
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // The answer of a write.
    struct Written {
        static constexpr std::uint64_t kType = HAYLEN_STORAGE_FILES_WRITTEN_TYPE;
        static constexpr std::string_view kTypeName = "haylen.storage.Files.Written";

        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageFilesWritten toC(const Written& value) noexcept {
            HaylenStorageFilesWritten result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Written fromC(const HaylenStorageFilesWritten& value) noexcept {
            Written result;
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // The answer of a removal.
    struct Removed {
        static constexpr std::uint64_t kType = HAYLEN_STORAGE_FILES_REMOVED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.storage.Files.Removed";

        bool removed{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageFilesRemoved toC(const Removed& value) noexcept {
            HaylenStorageFilesRemoved result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.removed = value.removed;
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Removed fromC(const HaylenStorageFilesRemoved& value) noexcept {
            Removed result;
            result.removed = value.removed;
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // The answer of a listing.
    struct Listing {
        static constexpr std::uint64_t kType = HAYLEN_STORAGE_FILES_LISTING_TYPE;
        static constexpr std::string_view kTypeName = "haylen.storage.Files.Listing";

        std::span<const HaylenString> paths{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageFilesListing toC(const Listing& value) noexcept {
            HaylenStorageFilesListing result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.paths = value.paths.data();
            result.pathsCount = value.paths.size();
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Listing fromC(const HaylenStorageFilesListing& value) noexcept {
            Listing result;
            result.paths = value.pathsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.paths, value.pathsCount);
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // How a file is written.
    struct WriteOptions {
        static constexpr std::uint64_t kType = HAYLEN_STORAGE_FILES_WRITE_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.storage.Files.WriteOptions";

        bool durable{};
        HaylenOwner owner{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageFilesWriteOptions toC(const WriteOptions& value) noexcept {
            HaylenStorageFilesWriteOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.durable = value.durable;
            result.owner = value.owner;
            return result;
        }
        [[nodiscard]] static WriteOptions fromC(const HaylenStorageFilesWriteOptions& value) noexcept {
            WriteOptions result;
            result.durable = value.durable;
            result.owner = value.owner;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.storage.Files";

    FilesClient() = default;
    explicit FilesClient(HaylenObject object) noexcept : table(static_cast<const HaylenStorageFilesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void read(std::string_view path, HaylenOwner owner, HaylenCallback answer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->read(self, haylen::core::ContractValues::toC(path), owner, answer, failure.getError());
        failure.check(code, kName, "read");
    }

    void write(std::string_view path, std::span<const std::byte> bytes, const FilesClient::WriteOptions& options, HaylenCallback answer) const {
        const HaylenStorageFilesWriteOptions optionsValue = FilesClient::WriteOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->write(self, haylen::core::ContractValues::toC(path), haylen::core::ContractValues::toC(bytes), &optionsValue, answer, failure.getError());
        failure.check(code, kName, "write");
    }

    void remove(std::string_view path, HaylenOwner owner, HaylenCallback answer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, haylen::core::ContractValues::toC(path), owner, answer, failure.getError());
        failure.check(code, kName, "remove");
    }

    void list(std::string_view folder, HaylenOwner owner, HaylenCallback answer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->list(self, haylen::core::ContractValues::toC(folder), owner, answer, failure.getError());
        failure.check(code, kName, "list");
    }

  private:
    const HaylenStorageFilesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::storage
