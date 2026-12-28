// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `25a29f67194d45b0418c7fc5ff87f9965225d2bd7be792893b6495ec41fe79a4`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenStorage.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::storage {

// The client of the service `haylen.storage.SaveSlots`, which calls the table of its provider. The save slots of the app, each one a JSON value with a summary, a save version, an origin, a checksum and a backup, which the scripts of `haylen.storage` read and write too. The calls run with the operations of the storage on the I/O pool and answer through their callbacks on the frame thread.
class SaveSlotsClient final {
  public:
    // What an import does when the slot of the device and the imported copy both changed. A copy that goes on from the other one never asks.
    enum class ImportPolicy : std::uint32_t {
        Refuse,
        Replace,
        Keep,
    };

    // How the copy of the device and the one from outside stand after an import, a push or a pull.
    enum class SyncState : std::uint32_t {
        Stored,
        Replaced,
        Unchanged,
        Behind,
        Conflict,
    };

    // What a slot tells without its data, for a menu that loads a game.
    struct Info {
        static constexpr std::uint64_t kType = HAYLEN_STORAGE_SAVE_SLOTS_INFO_TYPE;
        static constexpr std::string_view kTypeName = "haylen.storage.SaveSlots.Info";

        std::string_view slot{};
        std::string_view id{};
        std::int64_t savedAt{};
        std::string_view summary{};
        std::int32_t version{};
        bool recovered{};
        bool damaged{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageSaveSlotsInfo toC(const Info& value) noexcept {
            HaylenStorageSaveSlotsInfo result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.slot = haylen::core::ContractValues::toC(value.slot);
            result.id = haylen::core::ContractValues::toC(value.id);
            result.savedAt = value.savedAt;
            result.summary = haylen::core::ContractValues::toC(value.summary);
            result.version = value.version;
            result.recovered = value.recovered;
            result.damaged = value.damaged;
            return result;
        }
        [[nodiscard]] static Info fromC(const HaylenStorageSaveSlotsInfo& value) noexcept {
            Info result;
            result.slot = haylen::core::ContractValues::fromC(value.slot);
            result.id = haylen::core::ContractValues::fromC(value.id);
            result.savedAt = value.savedAt;
            result.summary = haylen::core::ContractValues::fromC(value.summary);
            result.version = value.version;
            result.recovered = value.recovered;
            result.damaged = value.damaged;
            result.next = value.header.next;
            return result;
        }
    };

    // What a write keeps.
    struct Save {
        static constexpr std::uint64_t kType = HAYLEN_STORAGE_SAVE_SLOTS_SAVE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.storage.SaveSlots.Save";

        std::string_view slot{};
        std::string_view data{};
        std::string_view summary{};
        HaylenOwner owner{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageSaveSlotsSave toC(const Save& value) noexcept {
            HaylenStorageSaveSlotsSave result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.slot = haylen::core::ContractValues::toC(value.slot);
            result.data = haylen::core::ContractValues::toC(value.data);
            result.summary = haylen::core::ContractValues::toC(value.summary);
            result.owner = value.owner;
            return result;
        }
        [[nodiscard]] static Save fromC(const HaylenStorageSaveSlotsSave& value) noexcept {
            Save result;
            result.slot = haylen::core::ContractValues::fromC(value.slot);
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.summary = haylen::core::ContractValues::fromC(value.summary);
            result.owner = value.owner;
            result.next = value.header.next;
            return result;
        }
    };

    // The answer of a write.
    struct Written {
        static constexpr std::uint64_t kType = HAYLEN_STORAGE_SAVE_SLOTS_WRITTEN_TYPE;
        static constexpr std::string_view kTypeName = "haylen.storage.SaveSlots.Written";

        SaveSlotsClient::Info info{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageSaveSlotsWritten toC(const Written& value) noexcept {
            HaylenStorageSaveSlotsWritten result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.info = SaveSlotsClient::Info::toC(value.info);
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Written fromC(const HaylenStorageSaveSlotsWritten& value) noexcept {
            Written result;
            result.info = SaveSlotsClient::Info::fromC(value.info);
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // The answer of a read.
    struct Loaded {
        static constexpr std::uint64_t kType = HAYLEN_STORAGE_SAVE_SLOTS_LOADED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.storage.SaveSlots.Loaded";

        bool found{};
        std::string_view data{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageSaveSlotsLoaded toC(const Loaded& value) noexcept {
            HaylenStorageSaveSlotsLoaded result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.found = value.found;
            result.data = haylen::core::ContractValues::toC(value.data);
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Loaded fromC(const HaylenStorageSaveSlotsLoaded& value) noexcept {
            Loaded result;
            result.found = value.found;
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // The answer of a removal.
    struct Removed {
        static constexpr std::uint64_t kType = HAYLEN_STORAGE_SAVE_SLOTS_REMOVED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.storage.SaveSlots.Removed";

        bool removed{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageSaveSlotsRemoved toC(const Removed& value) noexcept {
            HaylenStorageSaveSlotsRemoved result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.removed = value.removed;
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Removed fromC(const HaylenStorageSaveSlotsRemoved& value) noexcept {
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
        static constexpr std::uint64_t kType = HAYLEN_STORAGE_SAVE_SLOTS_LISTING_TYPE;
        static constexpr std::string_view kTypeName = "haylen.storage.SaveSlots.Listing";

        std::span<const HaylenStorageSaveSlotsInfo> slots{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageSaveSlotsListing toC(const Listing& value) noexcept {
            HaylenStorageSaveSlotsListing result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.slots = value.slots.data();
            result.slotsCount = value.slots.size();
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Listing fromC(const HaylenStorageSaveSlotsListing& value) noexcept {
            Listing result;
            result.slots = value.slotsCount == 0 ? std::span<const HaylenStorageSaveSlotsInfo>() : std::span<const HaylenStorageSaveSlotsInfo>(value.slots, value.slotsCount);
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // The answer of an export.
    struct Exported {
        static constexpr std::uint64_t kType = HAYLEN_STORAGE_SAVE_SLOTS_EXPORTED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.storage.SaveSlots.Exported";

        bool found{};
        std::span<const std::byte> bytes{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageSaveSlotsExported toC(const Exported& value) noexcept {
            HaylenStorageSaveSlotsExported result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.found = value.found;
            result.bytes = haylen::core::ContractValues::toC(value.bytes);
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Exported fromC(const HaylenStorageSaveSlotsExported& value) noexcept {
            Exported result;
            result.found = value.found;
            result.bytes = haylen::core::ContractValues::fromC(value.bytes);
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // The answer of an import.
    struct Imported {
        static constexpr std::uint64_t kType = HAYLEN_STORAGE_SAVE_SLOTS_IMPORTED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.storage.SaveSlots.Imported";

        SaveSlotsClient::SyncState state{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageSaveSlotsImported toC(const Imported& value) noexcept {
            HaylenStorageSaveSlotsImported result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.state = static_cast<std::uint32_t>(value.state);
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Imported fromC(const HaylenStorageSaveSlotsImported& value) noexcept {
            Imported result;
            result.state = static_cast<SaveSlotsClient::SyncState>(value.state);
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.storage.SaveSlots";

    SaveSlotsClient() = default;
    explicit SaveSlotsClient(HaylenObject object) noexcept : table(static_cast<const HaylenStorageSaveSlotsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void write(const SaveSlotsClient::Save& save, HaylenCallback answer) const {
        const HaylenStorageSaveSlotsSave saveValue = SaveSlotsClient::Save::toC(save);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->write(self, &saveValue, answer, failure.getError());
        failure.check(code, kName, "write");
    }

    void read(std::string_view slot, HaylenOwner owner, HaylenCallback answer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->read(self, haylen::core::ContractValues::toC(slot), owner, answer, failure.getError());
        failure.check(code, kName, "read");
    }

    void remove(std::string_view slot, HaylenOwner owner, HaylenCallback answer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, haylen::core::ContractValues::toC(slot), owner, answer, failure.getError());
        failure.check(code, kName, "remove");
    }

    void list(HaylenOwner owner, HaylenCallback answer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->list(self, owner, answer, failure.getError());
        failure.check(code, kName, "list");
    }

    void exportSlot(std::string_view slot, HaylenOwner owner, HaylenCallback answer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->exportSlot(self, haylen::core::ContractValues::toC(slot), owner, answer, failure.getError());
        failure.check(code, kName, "exportSlot");
    }

    void importSlot(std::string_view slot, std::span<const std::byte> bytes, SaveSlotsClient::ImportPolicy policy, HaylenOwner owner, HaylenCallback answer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->importSlot(self, haylen::core::ContractValues::toC(slot), haylen::core::ContractValues::toC(bytes), static_cast<std::uint32_t>(policy), owner, answer, failure.getError());
        failure.check(code, kName, "importSlot");
    }

  private:
    const HaylenStorageSaveSlotsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::storage

namespace haylen::core {

template <> struct EnumNames<haylen::storage::SaveSlotsClient::ImportPolicy> : EnumTable<haylen::storage::SaveSlotsClient::ImportPolicy> {
    static constexpr std::array<Entry, 3> kNames{{{"refuse", Value::Refuse}, {"replace", Value::Replace}, {"keep", Value::Keep}}};
};

template <> struct EnumNames<haylen::storage::SaveSlotsClient::SyncState> : EnumTable<haylen::storage::SaveSlotsClient::SyncState> {
    static constexpr std::array<Entry, 5> kNames{{{"stored", Value::Stored}, {"replaced", Value::Replaced}, {"unchanged", Value::Unchanged}, {"behind", Value::Behind}, {"conflict", Value::Conflict}}};
};

} // namespace haylen::core
