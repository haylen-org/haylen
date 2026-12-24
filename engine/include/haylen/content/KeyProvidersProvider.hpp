// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `b3123fab88bbc81d7dd76b7a4d6a3ff469dd65babe041761a41a5976ca197232`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/content/KeyProviderClient.hpp"
#include "haylen/content/KeyProvidersClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::content {

// The base of an implementation of `haylen.content.KeyProviders`, whose object fills the table of the contract with the functions of the class.
class KeyProvidersProvider {
  public:
    virtual ~KeyProvidersProvider() = default;

    KeyProvidersProvider(const KeyProvidersProvider&) = delete;
    KeyProvidersProvider& operator=(const KeyProvidersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] KeyProvidersClient getClient() noexcept {
        return KeyProvidersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static KeyProvidersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<KeyProvidersProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(KeyProviderClient provider, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle provider) = 0;

  protected:
    KeyProvidersProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenObject provider, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, KeyProvidersClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<KeyProviderClient>(provider, KeyProvidersClient::kName, "add", "provider");
            haylen::core::ContractArguments::requireOwner(owner, KeyProvidersClient::kName, "add", "owner");
            *result = static_cast<KeyProvidersProvider*>(self)->add(KeyProviderClient(provider), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle provider, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, KeyProvidersClient::kName, "remove", {}}, [&] { static_cast<KeyProvidersProvider*>(self)->remove(provider); });
    }

    [[nodiscard]] static const HaylenContentKeyProvidersTable& getTable() noexcept {
        static constexpr HaylenContentKeyProvidersTable table{.add = &KeyProvidersProvider::addEntry, .remove = &KeyProvidersProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::content
