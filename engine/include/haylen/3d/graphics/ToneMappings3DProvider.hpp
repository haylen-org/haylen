// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `a3cf6a75b5006c026426d151ce9f8b7c7b8babae0b13628b2099ed5efc9b4291`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/graphics/ToneMappings3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.ToneMappings3D`, whose object fills the table of the contract with the functions of the class.
class ToneMappings3DProvider {
  public:
    virtual ~ToneMappings3DProvider() = default;

    ToneMappings3DProvider(const ToneMappings3DProvider&) = delete;
    ToneMappings3DProvider& operator=(const ToneMappings3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ToneMappings3DClient getClient() noexcept {
        return ToneMappings3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ToneMappings3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ToneMappings3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ToneMappings3DClient getInner() const noexcept {
        return ToneMappings3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, std::span<const std::byte> shader, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle toneMapping) = 0;

  protected:
    ToneMappings3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenBytes shader, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ToneMappings3DClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireOwner(owner, ToneMappings3DClient::kName, "add", "owner");
            *result = static_cast<ToneMappings3DProvider*>(self)->add(haylen::core::ContractValues::fromC(name), haylen::core::ContractValues::fromC(shader), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle toneMapping, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ToneMappings3DClient::kName, "remove", {}}, [&] { static_cast<ToneMappings3DProvider*>(self)->remove(toneMapping); });
    }

    [[nodiscard]] static const HaylenGraphics3DToneMappings3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DToneMappings3DTable table{.add = &ToneMappings3DProvider::addEntry, .remove = &ToneMappings3DProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
