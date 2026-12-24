// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `4e6ad9a945a7d23b811f7027c03399e49c6f368156e6bc403067cceda3632df2`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/StageHookClient.hpp"
#include "haylen/core/StageHooksClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.StageHooks`, whose object fills the table of the contract with the functions of the class.
class StageHooksProvider {
  public:
    virtual ~StageHooksProvider() = default;

    StageHooksProvider(const StageHooksProvider&) = delete;
    StageHooksProvider& operator=(const StageHooksProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] StageHooksClient getClient() noexcept {
        return StageHooksClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static StageHooksProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<StageHooksProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(std::string_view stage, const StageHooksClient::Placement& placement, StageHookClient hook, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle hook) = 0;

  protected:
    StageHooksProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenString stage, const HaylenCoreStageHooksPlacement* placement, HaylenObject hook, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, StageHooksClient::kName, "add", {{placement == nullptr ? nullptr : &placement->header, HAYLEN_CORE_STAGE_HOOKS_PLACEMENT_TYPE, "haylen.core.StageHooks.Placement"}}}, [&] {
            core::ContractChain::requireKnown(placement->header.next, static_cast<StageHooksProvider*>(self)->getKnownChains(), StageHooksClient::kName, "add");
            core::ContractArguments::require(hook, StageHooksClient::kName, "add", "hook");
            *result = static_cast<StageHooksProvider*>(self)->add(core::ContractValues::fromC(stage), StageHooksClient::Placement::fromC(*placement), StageHookClient(hook), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle hook, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, StageHooksClient::kName, "remove", {}}, [&] { static_cast<StageHooksProvider*>(self)->remove(hook); });
    }

    [[nodiscard]] static const HaylenCoreStageHooksTable& getTable() noexcept {
        static constexpr HaylenCoreStageHooksTable table{.add = &StageHooksProvider::addEntry, .remove = &StageHooksProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::core
