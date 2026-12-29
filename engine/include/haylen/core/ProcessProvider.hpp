// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `3d464a19bbce3e8adcc6f49f7bfb8b2f61b98b776b4f5058e89391a8c57bd44b`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/ProcessClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.Process`, whose object fills the table of the contract with the functions of the class.
class ProcessProvider {
  public:
    virtual ~ProcessProvider() = default;

    ProcessProvider(const ProcessProvider&) = delete;
    ProcessProvider& operator=(const ProcessProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ProcessClient getClient() noexcept {
        return ProcessClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ProcessProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ProcessProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ProcessClient getInner() const noexcept {
        return ProcessClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void exit(std::int32_t status, std::string_view reason) = 0;
    virtual void holdEngine(std::string_view reason, HaylenOwner owner) = 0;

  protected:
    ProcessProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult exitEntry(void* self, int32_t status, HaylenString reason, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, [&] { static_cast<ProcessProvider*>(self)->exit(status, core::ContractValues::fromC(reason)); });
    }

    static HaylenResult holdEngineEntry(void* self, HaylenString reason, HaylenOwner owner, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, [&] { static_cast<ProcessProvider*>(self)->holdEngine(core::ContractValues::fromC(reason), owner); });
    }

    [[nodiscard]] static const HaylenCoreProcessTable& getTable() noexcept {
        static constexpr HaylenCoreProcessTable table{.exit = &ProcessProvider::exitEntry, .holdEngine = &ProcessProvider::holdEngineEntry};
        return table;
    }
};

} // namespace haylen::core
