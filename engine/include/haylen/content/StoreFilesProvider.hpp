// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `68d1225606b3a704d4bbb63dc8c6b68a410be7e7c283271a4a88f483a2f725c2`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/content/StoreFilesClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::content {

// The base of an implementation of `haylen.content.StoreFiles`, whose object fills the table of the contract with the functions of the class.
class StoreFilesProvider {
  public:
    virtual ~StoreFilesProvider() = default;

    StoreFilesProvider(const StoreFilesProvider&) = delete;
    StoreFilesProvider& operator=(const StoreFilesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] StoreFilesClient getClient() noexcept {
        return StoreFilesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static StoreFilesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<StoreFilesProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool exists(std::string_view name) = 0;
    [[nodiscard]] virtual std::uint64_t getSize(std::string_view name) = 0;
    virtual void readRange(std::string_view name, std::uint64_t offset, varn_dataview* target) = 0;
    virtual void write(std::string_view name, std::span<const std::byte> data) = 0;
    [[nodiscard]] virtual std::uint64_t append(std::string_view name, std::span<const std::byte> data) = 0;
    virtual void sync(std::string_view name) = 0;
    virtual void truncate(std::string_view name, std::uint64_t size) = 0;
    virtual void remove(std::string_view name) = 0;
    virtual void list(std::string_view folder, HaylenSink names) = 0;
    [[nodiscard]] virtual std::uint64_t getAvailableSpace() = 0;
    virtual void release() noexcept = 0;

  protected:
    StoreFilesProvider() = default;

  private:
    static HaylenResult existsEntry(void* self, HaylenString name, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<StoreFilesProvider*>(self)->exists(haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult getSizeEntry(void* self, HaylenString name, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<StoreFilesProvider*>(self)->getSize(haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult readRangeEntry(void* self, HaylenString name, uint64_t offset, varn_dataview* target, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<StoreFilesProvider*>(self)->readRange(haylen::core::ContractValues::fromC(name), offset, target); });
    }

    static HaylenResult writeEntry(void* self, HaylenString name, HaylenBytes data, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<StoreFilesProvider*>(self)->write(haylen::core::ContractValues::fromC(name), haylen::core::ContractValues::fromC(data)); });
    }

    static HaylenResult appendEntry(void* self, HaylenString name, HaylenBytes data, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<StoreFilesProvider*>(self)->append(haylen::core::ContractValues::fromC(name), haylen::core::ContractValues::fromC(data)); });
    }

    static HaylenResult syncEntry(void* self, HaylenString name, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<StoreFilesProvider*>(self)->sync(haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult truncateEntry(void* self, HaylenString name, uint64_t size, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<StoreFilesProvider*>(self)->truncate(haylen::core::ContractValues::fromC(name), size); });
    }

    static HaylenResult removeEntry(void* self, HaylenString name, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<StoreFilesProvider*>(self)->remove(haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult listEntry(void* self, HaylenString folder, HaylenSink names, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<StoreFilesProvider*>(self)->list(haylen::core::ContractValues::fromC(folder), names); });
    }

    static HaylenResult getAvailableSpaceEntry(void* self, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<StoreFilesProvider*>(self)->getAvailableSpace(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<StoreFilesProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenContentStoreFilesTable& getTable() noexcept {
        static constexpr HaylenContentStoreFilesTable table{.exists = &StoreFilesProvider::existsEntry, .getSize = &StoreFilesProvider::getSizeEntry, .readRange = &StoreFilesProvider::readRangeEntry, .write = &StoreFilesProvider::writeEntry, .append = &StoreFilesProvider::appendEntry, .sync = &StoreFilesProvider::syncEntry, .truncate = &StoreFilesProvider::truncateEntry, .remove = &StoreFilesProvider::removeEntry, .list = &StoreFilesProvider::listEntry, .getAvailableSpace = &StoreFilesProvider::getAvailableSpaceEntry, .release = &StoreFilesProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::content
