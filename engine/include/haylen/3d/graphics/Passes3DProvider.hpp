// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `9a72fc9031efd273cfa7b213c0c7b5aa3f8a7173e0f36b6f61ac518a548950ad`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/graphics/Passes3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.Passes3D`, whose object fills the table of the contract with the functions of the class.
class Passes3DProvider {
  public:
    virtual ~Passes3DProvider() = default;

    Passes3DProvider(const Passes3DProvider&) = delete;
    Passes3DProvider& operator=(const Passes3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Passes3DClient getClient() noexcept {
        return Passes3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Passes3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Passes3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Passes3DClient getInner() const noexcept {
        return Passes3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, const Passes3DClient::Options& options, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle pass) = 0;

  protected:
    Passes3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, const HaylenGraphics3DPasses3DOptions* options, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Passes3DClient::kName, "add", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS3D_PASSES3D_OPTIONS_TYPE, "haylen.graphics3d.Passes3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Passes3DProvider*>(self)->getKnownChains(), Passes3DClient::kName, "add");
            haylen::core::ContractArguments::requireOwner(owner, Passes3DClient::kName, "add", "owner");
            *result = static_cast<Passes3DProvider*>(self)->add(haylen::core::ContractValues::fromC(name), Passes3DClient::Options::fromC(*options), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle pass, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Passes3DClient::kName, "remove", {}}, [&] { static_cast<Passes3DProvider*>(self)->remove(pass); });
    }

    [[nodiscard]] static const HaylenGraphics3DPasses3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DPasses3DTable table{.add = &Passes3DProvider::addEntry, .remove = &Passes3DProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
