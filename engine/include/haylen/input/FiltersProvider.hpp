// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `2987c7b33639119ca79a15c02b83ef9d4d0ceb4721ccc7d53c04aba818bc9ab0`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/input/FilterClient.hpp"
#include "haylen/input/FiltersClient.hpp"

namespace haylen::input {

// The base of an implementation of `haylen.input.Filters`, whose object fills the table of the contract with the functions of the class.
class FiltersProvider {
  public:
    virtual ~FiltersProvider() = default;

    FiltersProvider(const FiltersProvider&) = delete;
    FiltersProvider& operator=(const FiltersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] FiltersClient getClient() noexcept {
        return FiltersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static FiltersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<FiltersProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] FiltersClient getInner() const noexcept {
        return FiltersClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(FilterClient filter, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle filter) = 0;

  protected:
    FiltersProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenObject filter, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FiltersClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<FilterClient>(filter, FiltersClient::kName, "add", "filter");
            haylen::core::ContractArguments::requireOwner(owner, FiltersClient::kName, "add", "owner");
            *result = static_cast<FiltersProvider*>(self)->add(FilterClient(filter), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle filter, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FiltersClient::kName, "remove", {}}, [&] { static_cast<FiltersProvider*>(self)->remove(filter); });
    }

    [[nodiscard]] static const HaylenInputFiltersTable& getTable() noexcept {
        static constexpr HaylenInputFiltersTable table{.add = &FiltersProvider::addEntry, .remove = &FiltersProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::input
