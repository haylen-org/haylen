// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `31cda0efb4a565d558e7b6a9b9ec7490cb5587f0ed94bf264e7cb4a58fc3ee07`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/PluginParametersClient.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.PluginParameters`, whose object fills the table of the contract with the functions of the class.
class PluginParametersProvider {
  public:
    virtual ~PluginParametersProvider() = default;

    PluginParametersProvider(const PluginParametersProvider&) = delete;
    PluginParametersProvider& operator=(const PluginParametersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PluginParametersClient getClient() noexcept {
        return PluginParametersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PluginParametersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PluginParametersProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] PluginParametersClient getInner() const noexcept {
        return PluginParametersClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual const core::Variant& get(std::string_view plugin) = 0;

  protected:
    PluginParametersProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult getEntry(void* self, HaylenString plugin, HaylenVariant* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, [&] { *result = core::ContractValues::toC(static_cast<PluginParametersProvider*>(self)->get(core::ContractValues::fromC(plugin))); });
    }

    [[nodiscard]] static const HaylenCorePluginParametersTable& getTable() noexcept {
        static constexpr HaylenCorePluginParametersTable table{.get = &PluginParametersProvider::getEntry};
        return table;
    }
};

} // namespace haylen::core
