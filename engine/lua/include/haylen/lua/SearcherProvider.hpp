// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `6d9357ab5db7b2acfca06ba843799d07220e3f890793800c970dc5e875cbea7b`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/SearcherClient.hpp"

namespace haylen::lua {

// The base of an implementation of `haylen.lua.Searcher`, whose object fills the table of the contract with the functions of the class.
class SearcherProvider {
  public:
    virtual ~SearcherProvider() = default;

    SearcherProvider(const SearcherProvider&) = delete;
    SearcherProvider& operator=(const SearcherProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SearcherClient getClient() noexcept {
        return SearcherClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SearcherProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SearcherProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view find(std::string_view name) noexcept = 0;

  protected:
    SearcherProvider() = default;

  private:
    static HaylenString findEntry(void* self, HaylenString name) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SearcherClient::kName, "find", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<SearcherProvider*>(self)->find(haylen::core::ContractValues::fromC(name))); });
    }

    [[nodiscard]] static const HaylenLuaSearcherTable& getTable() noexcept {
        static constexpr HaylenLuaSearcherTable table{.find = &SearcherProvider::findEntry};
        return table;
    }
};

} // namespace haylen::lua
