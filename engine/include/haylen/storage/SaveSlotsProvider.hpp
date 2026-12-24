// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `9217f2fd5e5420b077703bc1739bab88b0ed4ecfc04774cd6f8b819f04614e6e`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/storage/SaveSlotsClient.hpp"

namespace haylen::storage {

// The base of an implementation of `haylen.storage.SaveSlots`, whose object fills the table of the contract with the functions of the class.
class SaveSlotsProvider {
  public:
    virtual ~SaveSlotsProvider() = default;

    SaveSlotsProvider(const SaveSlotsProvider&) = delete;
    SaveSlotsProvider& operator=(const SaveSlotsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SaveSlotsClient getClient() noexcept {
        return SaveSlotsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SaveSlotsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SaveSlotsProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    virtual void write(const SaveSlotsClient::Save& save, HaylenCallback answer) = 0;
    virtual void read(std::string_view slot, HaylenOwner owner, HaylenCallback answer) = 0;
    virtual void remove(std::string_view slot, HaylenOwner owner, HaylenCallback answer) = 0;
    virtual void list(HaylenOwner owner, HaylenCallback answer) = 0;
    virtual void exportSlot(std::string_view slot, HaylenOwner owner, HaylenCallback answer) = 0;
    virtual void importSlot(std::string_view slot, std::span<const std::byte> bytes, SaveSlotsClient::ImportPolicy policy, HaylenOwner owner, HaylenCallback answer) = 0;

  protected:
    SaveSlotsProvider() = default;

  private:
    static HaylenResult writeEntry(void* self, const HaylenStorageSaveSlotsSave* save, HaylenCallback answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SaveSlotsClient::kName, "write", {{save == nullptr ? nullptr : &save->header, HAYLEN_STORAGE_SAVE_SLOTS_SAVE_TYPE, "haylen.storage.SaveSlots.Save"}}}, [&] {
            haylen::core::ContractArguments::check([&] {
                haylen::core::ContractChain::requireKnown(save->header.next, static_cast<SaveSlotsProvider*>(self)->getKnownChains(), SaveSlotsClient::kName, "write");
            }, [&]() noexcept {
                haylen::core::ContractArguments::release(answer);
                static_cast<SaveSlotsProvider*>(self)->releaseChain(save->header.next);
            });
            static_cast<SaveSlotsProvider*>(self)->write(SaveSlotsClient::Save::fromC(*save), answer);
        });
        // clang-format on
    }

    static HaylenResult readEntry(void* self, HaylenString slot, HaylenOwner owner, HaylenCallback answer, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SaveSlotsClient::kName, "read", {}}, [&] { static_cast<SaveSlotsProvider*>(self)->read(haylen::core::ContractValues::fromC(slot), owner, answer); });
    }

    static HaylenResult removeEntry(void* self, HaylenString slot, HaylenOwner owner, HaylenCallback answer, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SaveSlotsClient::kName, "remove", {}}, [&] { static_cast<SaveSlotsProvider*>(self)->remove(haylen::core::ContractValues::fromC(slot), owner, answer); });
    }

    static HaylenResult listEntry(void* self, HaylenOwner owner, HaylenCallback answer, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SaveSlotsClient::kName, "list", {}}, [&] { static_cast<SaveSlotsProvider*>(self)->list(owner, answer); });
    }

    static HaylenResult exportSlotEntry(void* self, HaylenString slot, HaylenOwner owner, HaylenCallback answer, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SaveSlotsClient::kName, "exportSlot", {}}, [&] { static_cast<SaveSlotsProvider*>(self)->exportSlot(haylen::core::ContractValues::fromC(slot), owner, answer); });
    }

    static HaylenResult importSlotEntry(void* self, HaylenString slot, HaylenBytes bytes, uint32_t policy, HaylenOwner owner, HaylenCallback answer, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SaveSlotsClient::kName, "importSlot", {}}, [&] { static_cast<SaveSlotsProvider*>(self)->importSlot(haylen::core::ContractValues::fromC(slot), haylen::core::ContractValues::fromC(bytes), static_cast<SaveSlotsClient::ImportPolicy>(policy), owner, answer); });
    }

    [[nodiscard]] static const HaylenStorageSaveSlotsTable& getTable() noexcept {
        static constexpr HaylenStorageSaveSlotsTable table{.write = &SaveSlotsProvider::writeEntry, .read = &SaveSlotsProvider::readEntry, .remove = &SaveSlotsProvider::removeEntry, .list = &SaveSlotsProvider::listEntry, .exportSlot = &SaveSlotsProvider::exportSlotEntry, .importSlot = &SaveSlotsProvider::importSlotEntry};
        return table;
    }
};

} // namespace haylen::storage
