// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `8598bf04601b03a21970e33a20faa03127244ec037ab27645ae609ae08c10322`.
#pragma once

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

    [[nodiscard]] static const HaylenStorageSaveSlotsTable& getTable() noexcept {
        static constexpr HaylenStorageSaveSlotsTable table{.write = &SaveSlotsProvider::writeEntry, .read = &SaveSlotsProvider::readEntry, .remove = &SaveSlotsProvider::removeEntry, .list = &SaveSlotsProvider::listEntry};
        return table;
    }
};

} // namespace haylen::storage
