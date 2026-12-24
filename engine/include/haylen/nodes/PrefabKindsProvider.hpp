// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `455aae563076d698987047e1516fae806299efa9ecdc7c9b443d6c53696e7ded`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/nodes/PrefabKindClient.hpp"
#include "haylen/nodes/PrefabKindsClient.hpp"

namespace haylen::nodes {

// The base of an implementation of `haylen.nodes.PrefabKinds`, whose object fills the table of the contract with the functions of the class.
class PrefabKindsProvider {
  public:
    virtual ~PrefabKindsProvider() = default;

    PrefabKindsProvider(const PrefabKindsProvider&) = delete;
    PrefabKindsProvider& operator=(const PrefabKindsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PrefabKindsClient getClient() noexcept {
        return PrefabKindsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PrefabKindsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PrefabKindsProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(std::string_view assetType, PrefabKindClient kind, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle kind) = 0;

  protected:
    PrefabKindsProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenString assetType, HaylenObject kind, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PrefabKindsClient::kName, "add", {}}, [&] { *result = static_cast<PrefabKindsProvider*>(self)->add(haylen::core::ContractValues::fromC(assetType), PrefabKindClient(kind), owner); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle kind, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PrefabKindsClient::kName, "remove", {}}, [&] { static_cast<PrefabKindsProvider*>(self)->remove(kind); });
    }

    [[nodiscard]] static const HaylenNodesPrefabKindsTable& getTable() noexcept {
        static constexpr HaylenNodesPrefabKindsTable table{.add = &PrefabKindsProvider::addEntry, .remove = &PrefabKindsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::nodes
