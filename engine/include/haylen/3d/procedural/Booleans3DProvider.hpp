// The command "haylen engine contract" generates this file from `engine/contract/procedural3d.json`, and the digest of the rest of the file is `ad9cf09f9600ed0eace763f546c1043c803b35d1fa2da2a9186b0cd31b28b9e0`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/procedural/Boolean3DClient.hpp"
#include "haylen/3d/procedural/Booleans3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::procedural3d {

// The base of an implementation of `haylen.procedural3d.Booleans3D`, whose object fills the table of the contract with the functions of the class.
class Booleans3DProvider {
  public:
    virtual ~Booleans3DProvider() = default;

    Booleans3DProvider(const Booleans3DProvider&) = delete;
    Booleans3DProvider& operator=(const Booleans3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Booleans3DClient getClient() noexcept {
        return Booleans3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Booleans3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Booleans3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Booleans3DClient getInner() const noexcept {
        return Booleans3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(Boolean3DClient boolean, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle boolean) = 0;
    [[nodiscard]] virtual Boolean3DClient getLatest() = 0;

  protected:
    Booleans3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenObject boolean, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Booleans3DClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<Boolean3DClient>(boolean, Booleans3DClient::kName, "add", "boolean");
            haylen::core::ContractArguments::requireOwner(owner, Booleans3DClient::kName, "add", "owner");
            *result = static_cast<Booleans3DProvider*>(self)->add(Boolean3DClient(boolean), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle boolean, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Booleans3DClient::kName, "remove", {}}, [&] { static_cast<Booleans3DProvider*>(self)->remove(boolean); });
    }

    static HaylenResult getLatestEntry(void* self, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Booleans3DClient::kName, "getLatest", {}}, [&] { *result = static_cast<Booleans3DProvider*>(self)->getLatest().getObject(); });
    }

    [[nodiscard]] static const HaylenProcedural3DBooleans3DTable& getTable() noexcept {
        static constexpr HaylenProcedural3DBooleans3DTable table{.add = &Booleans3DProvider::addEntry, .remove = &Booleans3DProvider::removeEntry, .getLatest = &Booleans3DProvider::getLatestEntry};
        return table;
    }
};

} // namespace haylen::procedural3d
