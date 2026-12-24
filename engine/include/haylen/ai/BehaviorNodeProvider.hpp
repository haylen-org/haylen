// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `ba66c21a0ff68a6af0d8a09fde2cfc3e08dc5994724576b9833468a6a2ff3b94`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/ai/BehaviorNodeClient.hpp"
#include "haylen/ai/BehaviorStatus.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::ai {

// The base of an implementation of `haylen.ai.BehaviorNode`, whose object fills the table of the contract with the functions of the class.
class BehaviorNodeProvider {
  public:
    virtual ~BehaviorNodeProvider() = default;

    BehaviorNodeProvider(const BehaviorNodeProvider&) = delete;
    BehaviorNodeProvider& operator=(const BehaviorNodeProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] BehaviorNodeClient getClient() noexcept {
        return BehaviorNodeClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static BehaviorNodeProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<BehaviorNodeProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint32_t getMemorySize() = 0;
    [[nodiscard]] virtual BehaviorStatus tick(const BehaviorNodeClient::Step& step) = 0;

  protected:
    BehaviorNodeProvider() = default;

  private:
    static HaylenResult getMemorySizeEntry(void* self, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorNodeClient::kName, "getMemorySize", {}}, [&] { *result = static_cast<BehaviorNodeProvider*>(self)->getMemorySize(); });
    }

    static HaylenResult tickEntry(void* self, const HaylenAiBehaviorNodeStep* step, uint32_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorNodeClient::kName, "tick", {{step == nullptr ? nullptr : &step->header, HAYLEN_AI_BEHAVIOR_NODE_STEP_TYPE, "haylen.ai.BehaviorNode.Step"}}}, [&] {
            haylen::core::ContractChain::requireKnown(step->header.next, static_cast<BehaviorNodeProvider*>(self)->getKnownChains(), BehaviorNodeClient::kName, "tick");
            *result = static_cast<std::uint32_t>(static_cast<BehaviorNodeProvider*>(self)->tick(BehaviorNodeClient::Step::fromC(*step)));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenAiBehaviorNodeTable& getTable() noexcept {
        static constexpr HaylenAiBehaviorNodeTable table{.getMemorySize = &BehaviorNodeProvider::getMemorySizeEntry, .tick = &BehaviorNodeProvider::tickEntry};
        return table;
    }
};

} // namespace haylen::ai
