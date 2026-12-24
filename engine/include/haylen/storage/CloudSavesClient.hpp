// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `392db6400953d7d3e5ccf1600bccac94750fad43be9108aecbb00a0c8efe55e7`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenStorage.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/storage/SaveSlotsClient.hpp"

namespace haylen::storage {

// The client of the service `haylen.storage.CloudSaves`, which calls the table of its provider. Moves the save slots of the app between the device and the backends of `SaveBackends`, such as the cloud saves of a store. Every call answers once through its callback on the frame thread, with the failure of the slot or of the backend. A backend that leaves before it answers fails the call.
class CloudSavesClient final {
  public:
    // The answer of a listing.
    struct Listing {
        std::span<const HaylenString> slots{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageCloudSavesListing toC(const Listing& value) noexcept {
            HaylenStorageCloudSavesListing result{};
            result.header.type = HAYLEN_STORAGE_CLOUD_SAVES_LISTING_TYPE;
            result.header.next = value.next;
            result.slots = value.slots.data();
            result.slotsCount = value.slots.size();
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Listing fromC(const HaylenStorageCloudSavesListing& value) noexcept {
            Listing result;
            result.slots = value.slotsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.slots, value.slotsCount);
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

    void pull(std::string_view backend, std::string_view slot, SaveSlotsClient::ImportPolicy policy, HaylenOwner owner, HaylenCallback answer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pull(self, haylen::core::ContractValues::toC(backend), haylen::core::ContractValues::toC(slot), static_cast<std::uint32_t>(policy), owner, answer, failure.getError());
        failure.check(code, kName, "pull");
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
