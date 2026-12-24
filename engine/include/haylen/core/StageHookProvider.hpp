// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `77379ce38787a32693befc6aaedaa7df80b5cef41345385d262f4f769643f602`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/StageHookClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.StageHook`, whose object fills the table of the contract with the functions of the class.
class StageHookProvider {
  public:
    virtual ~StageHookProvider() = default;

    StageHookProvider(const StageHookProvider&) = delete;
    StageHookProvider& operator=(const StageHookProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] StageHookClient getClient() noexcept {
        return StageHookClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static StageHookProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<StageHookProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void run(const StageHookClient::Context& context) = 0;

  protected:
    StageHookProvider() = default;

  private:
    static HaylenResult runEntry(void* self, const HaylenCoreStageHookContext* context, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, StageHookClient::kName, "run", {{context == nullptr ? nullptr : &context->header, HAYLEN_CORE_STAGE_HOOK_CONTEXT_TYPE, "haylen.core.StageHook.Context"}}}, [&] {
            core::ContractChain::requireKnown(context->header.next, static_cast<StageHookProvider*>(self)->getKnownChains(), StageHookClient::kName, "run");
            static_cast<StageHookProvider*>(self)->run(StageHookClient::Context::fromC(*context));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenCoreStageHookTable& getTable() noexcept {
        static constexpr HaylenCoreStageHookTable table{.run = &StageHookProvider::runEntry};
        return table;
    }
};

} // namespace haylen::core
