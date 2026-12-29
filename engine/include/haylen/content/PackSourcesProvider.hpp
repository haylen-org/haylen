// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `d40a6ac92df7b34f947ac7c6247167ae975544b95916fa4748b98fca936421c3`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/content/PackSourceClient.hpp"
#include "haylen/content/PackSourcesClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::content {

// The base of an implementation of `haylen.content.PackSources`, whose object fills the table of the contract with the functions of the class.
class PackSourcesProvider {
  public:
    virtual ~PackSourcesProvider() = default;

    PackSourcesProvider(const PackSourcesProvider&) = delete;
    PackSourcesProvider& operator=(const PackSourcesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PackSourcesClient getClient() noexcept {
        return PackSourcesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PackSourcesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PackSourcesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] PackSourcesClient getInner() const noexcept {
        return PackSourcesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(PackSourceClient source, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle source) = 0;

  protected:
    PackSourcesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenObject source, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PackSourcesClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<PackSourceClient>(source, PackSourcesClient::kName, "add", "source");
            haylen::core::ContractArguments::requireOwner(owner, PackSourcesClient::kName, "add", "owner");
            *result = static_cast<PackSourcesProvider*>(self)->add(PackSourceClient(source), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle source, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PackSourcesClient::kName, "remove", {}}, [&] { static_cast<PackSourcesProvider*>(self)->remove(source); });
    }

    [[nodiscard]] static const HaylenContentPackSourcesTable& getTable() noexcept {
        static constexpr HaylenContentPackSourcesTable table{.add = &PackSourcesProvider::addEntry, .remove = &PackSourcesProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::content
