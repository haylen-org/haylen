// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `d0899dc5c4015599c94105778c26181945ffd670052ee52ee7becf9788ff42b2`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenStorage.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::storage {

// The client of the interface `haylen.storage.SaveBackend`, which calls the table of its provider. A store of the save slots of the app outside the device, such as the cloud saves of a platform or of a service, which a plugin adds to `haylen.storage.SaveBackends` and which the app pushes slots to and pulls them from. A slot travels as the bytes of its file, which hold its origin, its time and a checksum, so the backend stores them as they are. Each call answers once through its callback on the frame thread, and later than the call or within it.
class SaveBackendClient final {
  public:
    // The answer of a call that returns nothing.
    struct Done {
        static constexpr std::uint64_t kType = HAYLEN_STORAGE_SAVE_BACKEND_DONE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.storage.SaveBackend.Done";

        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageSaveBackendDone toC(const Done& value) noexcept {
            HaylenStorageSaveBackendDone result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Done fromC(const HaylenStorageSaveBackendDone& value) noexcept {
            Done result;
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // The answer of a download.
    struct Downloaded {
        static constexpr std::uint64_t kType = HAYLEN_STORAGE_SAVE_BACKEND_DOWNLOADED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.storage.SaveBackend.Downloaded";

        bool found{};
        std::span<const std::byte> bytes{};
        std::string_view version{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageSaveBackendDownloaded toC(const Downloaded& value) noexcept {
            HaylenStorageSaveBackendDownloaded result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.found = value.found;
            result.bytes = haylen::core::ContractValues::toC(value.bytes);
            result.version = haylen::core::ContractValues::toC(value.version);
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Downloaded fromC(const HaylenStorageSaveBackendDownloaded& value) noexcept {
            Downloaded result;
            result.found = value.found;
            result.bytes = haylen::core::ContractValues::fromC(value.bytes);
            result.version = haylen::core::ContractValues::fromC(value.version);
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // The answer of a listing.
    struct Listed {
        static constexpr std::uint64_t kType = HAYLEN_STORAGE_SAVE_BACKEND_LISTED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.storage.SaveBackend.Listed";

        haylen::core::Variant slots{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageSaveBackendListed toC(const Listed& value) {
            HaylenStorageSaveBackendListed result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.slots = haylen::core::ContractValues::toC(value.slots);
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Listed fromC(const HaylenStorageSaveBackendListed& value) {
            Listed result;
            result.slots = haylen::core::ContractValues::fromC(value.slots);
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.storage.SaveBackend";

    SaveBackendClient() = default;
    explicit SaveBackendClient(HaylenObject object) noexcept : table(static_cast<const HaylenStorageSaveBackendTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->uploadSlot == nullptr) {
            return "the function \"uploadSlot\"";
        }
        if (table->downloadSlot == nullptr) {
            return "the function \"downloadSlot\"";
        }
        if (table->removeSlot == nullptr) {
            return "the function \"removeSlot\"";
        }
        if (table->listSlots == nullptr) {
            return "the function \"listSlots\"";
        }
        return {};
    }

    void uploadSlot(std::string_view slot, std::span<const std::byte> bytes, std::string_view expected, HaylenCallback done) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->uploadSlot(self, haylen::core::ContractValues::toC(slot), haylen::core::ContractValues::toC(bytes), haylen::core::ContractValues::toC(expected), done, failure.getError());
        failure.check(code, kName, "uploadSlot");
    }

    void downloadSlot(std::string_view slot, HaylenCallback done) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->downloadSlot(self, haylen::core::ContractValues::toC(slot), done, failure.getError());
        failure.check(code, kName, "downloadSlot");
    }

    void removeSlot(std::string_view slot, HaylenCallback done) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeSlot(self, haylen::core::ContractValues::toC(slot), done, failure.getError());
        failure.check(code, kName, "removeSlot");
    }

    void listSlots(HaylenCallback done) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listSlots(self, done, failure.getError());
        failure.check(code, kName, "listSlots");
    }

  private:
    const HaylenStorageSaveBackendTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::storage
