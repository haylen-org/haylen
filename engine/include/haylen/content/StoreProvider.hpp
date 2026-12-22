// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `cfe3b411615364a4bc32128d9a89848d69da9d816f6191c892aa44b3fb68c3f7`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/content/StoreClient.hpp"
#include "haylen/content/StoreFilesClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::content {

// The base of an implementation of `haylen.content.Store`, whose object fills the table of the contract with the functions of the class.
class StoreProvider {
  public:
    virtual ~StoreProvider() = default;

    StoreProvider(const StoreProvider&) = delete;
    StoreProvider& operator=(const StoreProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] StoreClient getClient() noexcept {
        return StoreClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static StoreProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<StoreProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual StoreFilesClient open(std::string_view identifier) = 0;
    virtual void release() noexcept = 0;

  protected:
    StoreProvider() = default;

  private:
    static HaylenResult openEntry(void* self, HaylenString identifier, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<StoreProvider*>(self)->open(haylen::core::ContractValues::fromC(identifier)).getObject(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<StoreProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenContentStoreTable& getTable() noexcept {
        static constexpr HaylenContentStoreTable table{.open = &StoreProvider::openEntry, .release = &StoreProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::content
