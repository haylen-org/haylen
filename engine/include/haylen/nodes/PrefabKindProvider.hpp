// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `a22ae35ad3d3946321356ea9330d3cfcc87b099890d8256403c367188509f00e`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/PrefabKindClient.hpp"

namespace haylen::nodes {

// The base of an implementation of `haylen.nodes.PrefabKind`, whose object fills the table of the contract with the functions of the class.
class PrefabKindProvider {
  public:
    virtual ~PrefabKindProvider() = default;

    PrefabKindProvider(const PrefabKindProvider&) = delete;
    PrefabKindProvider& operator=(const PrefabKindProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PrefabKindClient getClient() noexcept {
        return PrefabKindClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PrefabKindProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PrefabKindProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void check(const haylen::core::Variant& options) = 0;
    [[nodiscard]] virtual std::uint32_t getDimension(const PrefabKindClient::Source& source) = 0;
    [[nodiscard]] virtual std::uint64_t build(const PrefabKindClient::Source& source, const PrefabKindClient::Target& target) = 0;

  protected:
    PrefabKindProvider() = default;

  private:
    static HaylenResult checkEntry(void* self, HaylenVariant options, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PrefabKindClient::kName, "check", {}}, [&] { static_cast<PrefabKindProvider*>(self)->check(haylen::core::ContractValues::fromC(options)); });
    }

    static HaylenResult getDimensionEntry(void* self, const HaylenNodesPrefabKindSource* source, uint32_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PrefabKindClient::kName, "getDimension", {{source == nullptr ? nullptr : &source->header, HAYLEN_NODES_PREFAB_KIND_SOURCE_TYPE, "haylen.nodes.PrefabKind.Source"}}}, [&] {
            haylen::core::ContractChain::requireKnown(source->header.next, static_cast<PrefabKindProvider*>(self)->getKnownChains(), PrefabKindClient::kName, "getDimension");
            *result = static_cast<PrefabKindProvider*>(self)->getDimension(PrefabKindClient::Source::fromC(*source));
        });
        // clang-format on
    }

    static HaylenResult buildEntry(void* self, const HaylenNodesPrefabKindSource* source, const HaylenNodesPrefabKindTarget* target, uint64_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PrefabKindClient::kName, "build", {{source == nullptr ? nullptr : &source->header, HAYLEN_NODES_PREFAB_KIND_SOURCE_TYPE, "haylen.nodes.PrefabKind.Source"}, {target == nullptr ? nullptr : &target->header, HAYLEN_NODES_PREFAB_KIND_TARGET_TYPE, "haylen.nodes.PrefabKind.Target"}}}, [&] {
            haylen::core::ContractChain::requireKnown(source->header.next, static_cast<PrefabKindProvider*>(self)->getKnownChains(), PrefabKindClient::kName, "build");
            haylen::core::ContractChain::requireKnown(target->header.next, static_cast<PrefabKindProvider*>(self)->getKnownChains(), PrefabKindClient::kName, "build");
            *result = static_cast<PrefabKindProvider*>(self)->build(PrefabKindClient::Source::fromC(*source), PrefabKindClient::Target::fromC(*target));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenNodesPrefabKindTable& getTable() noexcept {
        static constexpr HaylenNodesPrefabKindTable table{.check = &PrefabKindProvider::checkEntry, .getDimension = &PrefabKindProvider::getDimensionEntry, .build = &PrefabKindProvider::buildEntry};
        return table;
    }
};

} // namespace haylen::nodes
