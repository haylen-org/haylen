// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `be658feaa5e7daf20b33001d2c58cbe49e8b91e7ad3bc3ac861ae2113b65c6e2`.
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

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SaveSlotsClient getInner() const noexcept {
        return SaveSlotsClient(inner);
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
    HaylenObject inner{};

    static HaylenResult writeEntry(void* self, const HaylenStorageSaveSlotsSave* save, HaylenCallback answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SaveSlotsClient::kName, "write", {{save == nullptr ? nullptr : &save->header, HAYLEN_STORAGE_SAVE_SLOTS_SAVE_TYPE, "haylen.storage.SaveSlots.Save"}}}, [&]() noexcept {
            if (save != nullptr && save->header.type == HAYLEN_STORAGE_SAVE_SLOTS_SAVE_TYPE) {
                static_cast<SaveSlotsProvider*>(self)->releaseChain(save->header.next);
            }
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(save->header.next, static_cast<SaveSlotsProvider*>(self)->getKnownChains(), SaveSlotsClient::kName, "write");
            const auto saveValue = SaveSlotsClient::Save::fromC(*save);
            handed.pass();
            static_cast<SaveSlotsProvider*>(self)->write(saveValue, answer);
        });
        // clang-format on
    }

    static HaylenResult readEntry(void* self, HaylenString slot, HaylenOwner owner, HaylenCallback answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SaveSlotsClient::kName, "read", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<SaveSlotsProvider*>(self)->read(haylen::core::ContractValues::fromC(slot), owner, answer);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenString slot, HaylenOwner owner, HaylenCallback answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SaveSlotsClient::kName, "remove", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<SaveSlotsProvider*>(self)->remove(haylen::core::ContractValues::fromC(slot), owner, answer);
        });
        // clang-format on
    }

    static HaylenResult listEntry(void* self, HaylenOwner owner, HaylenCallback answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SaveSlotsClient::kName, "list", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<SaveSlotsProvider*>(self)->list(owner, answer);
        });
        // clang-format on
    }

    static HaylenResult exportSlotEntry(void* self, HaylenString slot, HaylenOwner owner, HaylenCallback answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SaveSlotsClient::kName, "exportSlot", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<SaveSlotsProvider*>(self)->exportSlot(haylen::core::ContractValues::fromC(slot), owner, answer);
        });
        // clang-format on
    }

    static HaylenResult importSlotEntry(void* self, HaylenString slot, HaylenBytes bytes, uint32_t policy, HaylenOwner owner, HaylenCallback answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SaveSlotsClient::kName, "importSlot", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<SaveSlotsProvider*>(self)->importSlot(haylen::core::ContractValues::fromC(slot), haylen::core::ContractValues::fromC(bytes), static_cast<SaveSlotsClient::ImportPolicy>(policy), owner, answer);
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenStorageSaveSlotsTable& getTable() noexcept {
        static constexpr HaylenStorageSaveSlotsTable table{.write = &SaveSlotsProvider::writeEntry, .read = &SaveSlotsProvider::readEntry, .remove = &SaveSlotsProvider::removeEntry, .list = &SaveSlotsProvider::listEntry, .exportSlot = &SaveSlotsProvider::exportSlotEntry, .importSlot = &SaveSlotsProvider::importSlotEntry};
        return table;
    }
};

} // namespace haylen::storage
