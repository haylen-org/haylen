// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `bbbd80bcb1b918c1b6650203ff83974ad66bd92d5b30248c3f63bab061e87fbc`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/storage/SaveBackendClient.hpp"

namespace haylen::storage {

// The base of an implementation of `haylen.storage.SaveBackend`, whose object fills the table of the contract with the functions of the class.
class SaveBackendProvider {
  public:
    virtual ~SaveBackendProvider() = default;

    SaveBackendProvider(const SaveBackendProvider&) = delete;
    SaveBackendProvider& operator=(const SaveBackendProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SaveBackendClient getClient() noexcept {
        return SaveBackendClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SaveBackendProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SaveBackendProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void uploadSlot(std::string_view slot, std::span<const std::byte> bytes, std::string_view expected, HaylenCallback done) = 0;
    virtual void downloadSlot(std::string_view slot, HaylenCallback done) = 0;
    virtual void removeSlot(std::string_view slot, HaylenCallback done) = 0;
    virtual void listSlots(HaylenCallback done) = 0;

  protected:
    SaveBackendProvider() = default;

  private:
    static HaylenResult uploadSlotEntry(void* self, HaylenString slot, HaylenBytes bytes, HaylenString expected, HaylenCallback done, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SaveBackendClient::kName, "uploadSlot", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(done);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<SaveBackendProvider*>(self)->uploadSlot(haylen::core::ContractValues::fromC(slot), haylen::core::ContractValues::fromC(bytes), haylen::core::ContractValues::fromC(expected), done);
        });
        // clang-format on
    }

    static HaylenResult downloadSlotEntry(void* self, HaylenString slot, HaylenCallback done, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SaveBackendClient::kName, "downloadSlot", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(done);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<SaveBackendProvider*>(self)->downloadSlot(haylen::core::ContractValues::fromC(slot), done);
        });
        // clang-format on
    }

    static HaylenResult removeSlotEntry(void* self, HaylenString slot, HaylenCallback done, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SaveBackendClient::kName, "removeSlot", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(done);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<SaveBackendProvider*>(self)->removeSlot(haylen::core::ContractValues::fromC(slot), done);
        });
        // clang-format on
    }

    static HaylenResult listSlotsEntry(void* self, HaylenCallback done, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SaveBackendClient::kName, "listSlots", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(done);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<SaveBackendProvider*>(self)->listSlots(done);
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenStorageSaveBackendTable& getTable() noexcept {
        static constexpr HaylenStorageSaveBackendTable table{.uploadSlot = &SaveBackendProvider::uploadSlotEntry, .downloadSlot = &SaveBackendProvider::downloadSlotEntry, .removeSlot = &SaveBackendProvider::removeSlotEntry, .listSlots = &SaveBackendProvider::listSlotsEntry};
        return table;
    }
};

} // namespace haylen::storage
