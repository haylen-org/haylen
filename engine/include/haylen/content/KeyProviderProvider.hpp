// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `a7dcac2eaef756edb4d60c61c8f6c5b0d3327b740cfa115e17fe244c9df95bbf`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/content/KeyProviderClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::content {

// The base of an implementation of `haylen.content.KeyProvider`, whose object fills the table of the contract with the functions of the class.
class KeyProviderProvider {
  public:
    virtual ~KeyProviderProvider() = default;

    KeyProviderProvider(const KeyProviderProvider&) = delete;
    KeyProviderProvider& operator=(const KeyProviderProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] KeyProviderClient getClient() noexcept {
        return KeyProviderClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void getKeyIds(HaylenSink ids) = 0;
    [[nodiscard]] virtual bool getKey(std::span<const std::byte> id, varn_dataview* target) = 0;
    virtual void requestKey(std::span<const std::byte> id, HaylenCallback done) = 0;
    virtual void release() noexcept = 0;

  protected:
    KeyProviderProvider() = default;

  private:
    static HaylenResult getKeyIdsEntry(void* self, HaylenSink ids, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, [&] { static_cast<KeyProviderProvider*>(self)->getKeyIds(ids); });
    }

    static HaylenResult getKeyEntry(void* self, HaylenBytes id, varn_dataview* target, bool* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, [&] { *result = static_cast<KeyProviderProvider*>(self)->getKey(core::ContractValues::fromC(id), target); });
    }

    static HaylenResult requestKeyEntry(void* self, HaylenBytes id, HaylenCallback done, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, [&] { static_cast<KeyProviderProvider*>(self)->requestKey(core::ContractValues::fromC(id), done); });
    }

    static void releaseEntry(void* self) noexcept {
        core::ContractGuard::call([&]() noexcept { static_cast<KeyProviderProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenContentKeyProviderTable& getTable() noexcept {
        static constexpr HaylenContentKeyProviderTable table{.getKeyIds = &KeyProviderProvider::getKeyIdsEntry, .getKey = &KeyProviderProvider::getKeyEntry, .requestKey = &KeyProviderProvider::requestKeyEntry, .release = &KeyProviderProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::content
