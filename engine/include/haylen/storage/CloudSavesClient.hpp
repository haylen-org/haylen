// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `4dcba82f7f80d47e13c654d0837c651db89dc14fef8bb933c0df2f28277391f0`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenStorage.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/storage/SaveSlotsClient.hpp"

namespace haylen::storage {

// The client of the service `haylen.storage.CloudSaves`, which calls the table of its provider. Moves the save slots of the app between the device and the backends of `SaveBackends`, such as the cloud saves of a store. A copy takes the place of another one only when it goes on from it, so two devices that both played end in the state `conflict`, which changes nothing until `resolve` gets the choice of the player. Every call answers once through its callback on the frame thread, with the failure of the slot or of the backend. A backend that leaves before it answers fails the call.
class CloudSavesClient final {
  public:
    // What the player chose in a conflict, in the words of the policies of an import.
    enum class Choice : std::uint32_t {
        Keep,
        Replace,
        Merge,
    };

    // The answer of a push, a pull or a resolution.
    struct Synced {
        static constexpr std::uint64_t kType = HAYLEN_STORAGE_CLOUD_SAVES_SYNCED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.storage.CloudSaves.Synced";

        SaveSlotsClient::SyncState state{};
        SaveSlotsClient::Info device{};
        SaveSlotsClient::Info cloud{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageCloudSavesSynced toC(const Synced& value) noexcept {
            HaylenStorageCloudSavesSynced result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.state = static_cast<std::uint32_t>(value.state);
            result.device = SaveSlotsClient::Info::toC(value.device);
            result.cloud = SaveSlotsClient::Info::toC(value.cloud);
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Synced fromC(const HaylenStorageCloudSavesSynced& value) noexcept {
            Synced result;
            result.state = static_cast<SaveSlotsClient::SyncState>(value.state);
            result.device = SaveSlotsClient::Info::fromC(value.device);
            result.cloud = SaveSlotsClient::Info::fromC(value.cloud);
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // The choice of a player between the two copies of a conflict.
    struct Resolution {
        static constexpr std::uint64_t kType = HAYLEN_STORAGE_CLOUD_SAVES_RESOLUTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.storage.CloudSaves.Resolution";

        std::string_view slot{};
        std::string_view device{};
        std::string_view cloud{};
        CloudSavesClient::Choice choice{};
        std::string_view data{};
        std::string_view summary{};
        HaylenOwner owner{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageCloudSavesResolution toC(const Resolution& value) noexcept {
            HaylenStorageCloudSavesResolution result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.slot = haylen::core::ContractValues::toC(value.slot);
            result.device = haylen::core::ContractValues::toC(value.device);
            result.cloud = haylen::core::ContractValues::toC(value.cloud);
            result.choice = static_cast<std::uint32_t>(value.choice);
            result.data = haylen::core::ContractValues::toC(value.data);
            result.summary = haylen::core::ContractValues::toC(value.summary);
            result.owner = value.owner;
            return result;
        }
        [[nodiscard]] static Resolution fromC(const HaylenStorageCloudSavesResolution& value) noexcept {
            Resolution result;
            result.slot = haylen::core::ContractValues::fromC(value.slot);
            result.device = haylen::core::ContractValues::fromC(value.device);
            result.cloud = haylen::core::ContractValues::fromC(value.cloud);
            result.choice = static_cast<CloudSavesClient::Choice>(value.choice);
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.summary = haylen::core::ContractValues::fromC(value.summary);
            result.owner = value.owner;
            result.next = value.header.next;
            return result;
        }
    };

    // The answer of a listing.
    struct Listing {
        static constexpr std::uint64_t kType = HAYLEN_STORAGE_CLOUD_SAVES_LISTING_TYPE;
        static constexpr std::string_view kTypeName = "haylen.storage.CloudSaves.Listing";

        std::span<const HaylenStorageSaveSlotsInfo> slots{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageCloudSavesListing toC(const Listing& value) noexcept {
            HaylenStorageCloudSavesListing result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.slots = value.slots.data();
            result.slotsCount = value.slots.size();
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Listing fromC(const HaylenStorageCloudSavesListing& value) noexcept {
            Listing result;
            result.slots = value.slotsCount == 0 ? std::span<const HaylenStorageSaveSlotsInfo>() : std::span<const HaylenStorageSaveSlotsInfo>(value.slots, value.slotsCount);
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.storage.CloudSaves";

    CloudSavesClient() = default;
    explicit CloudSavesClient(HaylenObject object) noexcept : table(static_cast<const HaylenStorageCloudSavesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void push(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->push(self, haylen::core::ContractValues::toC(backend), haylen::core::ContractValues::toC(slot), owner, answer, failure.getError());
        failure.check(code, kName, "push");
    }

    void pull(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pull(self, haylen::core::ContractValues::toC(backend), haylen::core::ContractValues::toC(slot), owner, answer, failure.getError());
        failure.check(code, kName, "pull");
    }

    void resolve(std::string_view backend, const CloudSavesClient::Resolution& resolution, HaylenCallback answer) const {
        const HaylenStorageCloudSavesResolution resolutionValue = CloudSavesClient::Resolution::toC(resolution);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->resolve(self, haylen::core::ContractValues::toC(backend), &resolutionValue, answer, failure.getError());
        failure.check(code, kName, "resolve");
    }

    void readRemote(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readRemote(self, haylen::core::ContractValues::toC(backend), haylen::core::ContractValues::toC(slot), owner, answer, failure.getError());
        failure.check(code, kName, "readRemote");
    }

    void list(std::string_view backend, HaylenOwner owner, HaylenCallback answer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->list(self, haylen::core::ContractValues::toC(backend), owner, answer, failure.getError());
        failure.check(code, kName, "list");
    }

    void remove(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, haylen::core::ContractValues::toC(backend), haylen::core::ContractValues::toC(slot), owner, answer, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenStorageCloudSavesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::storage

namespace haylen::core {

template <> struct EnumNames<haylen::storage::CloudSavesClient::Choice> : EnumTable<haylen::storage::CloudSavesClient::Choice> {
    static constexpr std::array<Entry, 3> kNames{{{"keep", Value::Keep}, {"replace", Value::Replace}, {"merge", Value::Merge}}};
};

} // namespace haylen::core
