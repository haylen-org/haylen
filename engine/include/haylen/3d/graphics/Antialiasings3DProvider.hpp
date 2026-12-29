// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `67b7e687c0724325d7a57e925f89d500e2f7313ddfe39498c269664d7ba4e6fe`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/graphics/Antialiasing3DClient.hpp"
#include "haylen/3d/graphics/Antialiasings3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.Antialiasings3D`, whose object fills the table of the contract with the functions of the class.
class Antialiasings3DProvider {
  public:
    virtual ~Antialiasings3DProvider() = default;

    Antialiasings3DProvider(const Antialiasings3DProvider&) = delete;
    Antialiasings3DProvider& operator=(const Antialiasings3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Antialiasings3DClient getClient() noexcept {
        return Antialiasings3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Antialiasings3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Antialiasings3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Antialiasings3DClient getInner() const noexcept {
        return Antialiasings3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, Antialiasing3DClient method, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle method) = 0;

  protected:
    Antialiasings3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject method, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Antialiasings3DClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<Antialiasing3DClient>(method, Antialiasings3DClient::kName, "add", "method");
            haylen::core::ContractArguments::requireOwner(owner, Antialiasings3DClient::kName, "add", "owner");
            *result = static_cast<Antialiasings3DProvider*>(self)->add(haylen::core::ContractValues::fromC(name), Antialiasing3DClient(method), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle method, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Antialiasings3DClient::kName, "remove", {}}, [&] { static_cast<Antialiasings3DProvider*>(self)->remove(method); });
    }

    [[nodiscard]] static const HaylenGraphics3DAntialiasings3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DAntialiasings3DTable table{.add = &Antialiasings3DProvider::addEntry, .remove = &Antialiasings3DProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
