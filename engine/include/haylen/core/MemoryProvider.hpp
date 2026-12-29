// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `d381dd23e66ca7c43702c6c81915800fe61e7540de34471273d7cf778acd8c59`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/MemoryClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.Memory`, whose object fills the table of the contract with the functions of the class.
class MemoryProvider {
  public:
    virtual ~MemoryProvider() = default;

    MemoryProvider(const MemoryProvider&) = delete;
    MemoryProvider& operator=(const MemoryProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] MemoryClient getClient() noexcept {
        return MemoryClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static MemoryProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<MemoryProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] MemoryClient getInner() const noexcept {
        return MemoryClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void track(HaylenName category, std::int64_t bytes) noexcept = 0;
    [[nodiscard]] virtual MemoryClient::Usage getUsage(HaylenName category) = 0;
    virtual void listUsages(HaylenSink usages) noexcept = 0;

  protected:
    MemoryProvider() = default;

  private:
    HaylenObject inner{};

    static void trackEntry(void* self, HaylenName category, int64_t bytes) noexcept {
        core::ContractGuard::call([&]() noexcept { static_cast<MemoryProvider*>(self)->track(category, bytes); });
    }

    static HaylenResult getUsageEntry(void* self, HaylenName category, HaylenCoreMemoryUsage* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, [&] { *result = MemoryClient::Usage::toC(static_cast<MemoryProvider*>(self)->getUsage(category)); });
    }

    static void listUsagesEntry(void* self, HaylenSink usages) noexcept {
        core::ContractGuard::call([&]() noexcept { static_cast<MemoryProvider*>(self)->listUsages(usages); });
    }

    [[nodiscard]] static const HaylenCoreMemoryTable& getTable() noexcept {
        static constexpr HaylenCoreMemoryTable table{.track = &MemoryProvider::trackEntry, .getUsage = &MemoryProvider::getUsageEntry, .listUsages = &MemoryProvider::listUsagesEntry};
        return table;
    }
};

} // namespace haylen::core
