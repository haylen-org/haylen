// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `408c2b9e141cc9a6117d813b0c277b4a8d29ce79fd14ebbcd85808a32cc36c74`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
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

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(FilterClient filter, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle filter) = 0;

  protected:
    FiltersProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenObject filter, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, FiltersClient::kName, "add", {}}, [&] { *result = static_cast<FiltersProvider*>(self)->add(FilterClient(filter), owner); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle filter, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, FiltersClient::kName, "remove", {}}, [&] { static_cast<FiltersProvider*>(self)->remove(filter); });
    }

    [[nodiscard]] static const HaylenInputFiltersTable& getTable() noexcept {
        static constexpr HaylenInputFiltersTable table{.add = &FiltersProvider::addEntry, .remove = &FiltersProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::input
