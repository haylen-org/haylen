// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `32fc1d627b621644d813fbf0bb766755ba56bdfbead62e49e300792bda5367d7`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/DataViewsClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.DataViews`, whose object fills the table of the contract with the functions of the class.
class DataViewsProvider {
  public:
    virtual ~DataViewsProvider() = default;

    DataViewsProvider(const DataViewsProvider&) = delete;
    DataViewsProvider& operator=(const DataViewsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] DataViewsClient getClient() noexcept {
        return DataViewsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static DataViewsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<DataViewsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] DataViewsClient getInner() const noexcept {
        return DataViewsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual varn_dataview* allocate(std::uint64_t size) = 0;
    virtual void retain(varn_dataview* view) = 0;
    virtual void release(varn_dataview* view) = 0;
    [[nodiscard]] virtual std::span<const std::byte> read(varn_dataview* view) = 0;
    virtual void write(varn_dataview* view, std::uint64_t offset, std::span<const std::byte> bytes) = 0;
    [[nodiscard]] virtual std::string_view getToken(varn_dataview* view) = 0;

  protected:
    DataViewsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult allocateEntry(void* self, uint64_t size, varn_dataview** result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<DataViewsProvider*>(self)->allocate(size); });
    }

    static HaylenResult retainEntry(void* self, varn_dataview* view, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<DataViewsProvider*>(self)->retain(view); });
    }

    static HaylenResult releaseEntry(void* self, varn_dataview* view, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<DataViewsProvider*>(self)->release(view); });
    }

    static HaylenResult readEntry(void* self, varn_dataview* view, HaylenBytes* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = haylen::core::ContractValues::toC(static_cast<DataViewsProvider*>(self)->read(view)); });
    }

    static HaylenResult writeEntry(void* self, varn_dataview* view, uint64_t offset, HaylenBytes bytes, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<DataViewsProvider*>(self)->write(view, offset, haylen::core::ContractValues::fromC(bytes)); });
    }

    static HaylenResult getTokenEntry(void* self, varn_dataview* view, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DataViewsClient::kName, "getToken", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<DataViewsProvider*>(self)->getToken(view)); });
    }

    [[nodiscard]] static const HaylenPlatformDataViewsTable& getTable() noexcept {
        static constexpr HaylenPlatformDataViewsTable table{.allocate = &DataViewsProvider::allocateEntry, .retain = &DataViewsProvider::retainEntry, .release = &DataViewsProvider::releaseEntry, .read = &DataViewsProvider::readEntry, .write = &DataViewsProvider::writeEntry, .getToken = &DataViewsProvider::getTokenEntry};
        return table;
    }
};

} // namespace haylen::platform
