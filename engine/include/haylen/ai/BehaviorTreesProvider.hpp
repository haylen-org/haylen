// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `f3cd054e2d016895b0ba6ba5dc78478dc2b6b07ab55e2030b9d0f6ee6674629d`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/ai/BehaviorStatus.hpp"
#include "haylen/ai/BehaviorTreesClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::ai {

// The base of an implementation of `haylen.ai.BehaviorTrees`, whose object fills the table of the contract with the functions of the class.
class BehaviorTreesProvider {
  public:
    virtual ~BehaviorTreesProvider() = default;

    BehaviorTreesProvider(const BehaviorTreesProvider&) = delete;
    BehaviorTreesProvider& operator=(const BehaviorTreesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] BehaviorTreesClient getClient() noexcept {
        return BehaviorTreesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static BehaviorTreesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<BehaviorTreesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] BehaviorTreesClient getInner() const noexcept {
        return BehaviorTreesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const BehaviorTreesClient::Options& options) = 0;
    virtual void release(HaylenHandle tree) = 0;
    [[nodiscard]] virtual BehaviorStatus tick(HaylenHandle tree, float deltaSeconds) = 0;
    virtual void reset(HaylenHandle tree) = 0;
    [[nodiscard]] virtual const haylen::core::Variant& getValue(HaylenHandle tree, std::string_view key) = 0;
    virtual void setValue(HaylenHandle tree, std::string_view key, const haylen::core::Variant& value) = 0;
    [[nodiscard]] virtual BehaviorStatus tickChild(std::uint64_t node, std::uint32_t index, float deltaSeconds) = 0;
    virtual void resetChild(std::uint64_t node, std::uint32_t index) = 0;
    [[nodiscard]] virtual const haylen::core::Variant& getNodeValue(std::uint64_t node, std::string_view key) = 0;
    virtual void setNodeValue(std::uint64_t node, std::string_view key, const haylen::core::Variant& value) = 0;

  protected:
    BehaviorTreesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenAiBehaviorTreesOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorTreesClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_AI_BEHAVIOR_TREES_OPTIONS_TYPE, "haylen.ai.BehaviorTrees.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<BehaviorTreesProvider*>(self)->getKnownChains(), BehaviorTreesClient::kName, "create");
            *result = static_cast<BehaviorTreesProvider*>(self)->create(owner, BehaviorTreesClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle tree, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorTreesClient::kName, "release", {}}, [&] { static_cast<BehaviorTreesProvider*>(self)->release(tree); });
    }

    static HaylenResult tickEntry(void* self, HaylenHandle tree, float deltaSeconds, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorTreesClient::kName, "tick", {}}, [&] { *result = static_cast<std::uint32_t>(static_cast<BehaviorTreesProvider*>(self)->tick(tree, deltaSeconds)); });
    }

    static HaylenResult resetEntry(void* self, HaylenHandle tree, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorTreesClient::kName, "reset", {}}, [&] { static_cast<BehaviorTreesProvider*>(self)->reset(tree); });
    }

    static HaylenResult getValueEntry(void* self, HaylenHandle tree, HaylenString key, HaylenVariant* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorTreesClient::kName, "getValue", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<BehaviorTreesProvider*>(self)->getValue(tree, haylen::core::ContractValues::fromC(key))); });
    }

    static HaylenResult setValueEntry(void* self, HaylenHandle tree, HaylenString key, HaylenVariant value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorTreesClient::kName, "setValue", {}}, [&] { static_cast<BehaviorTreesProvider*>(self)->setValue(tree, haylen::core::ContractValues::fromC(key), haylen::core::ContractValues::fromC(value)); });
    }

    static HaylenResult tickChildEntry(void* self, uint64_t node, uint32_t index, float deltaSeconds, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorTreesClient::kName, "tickChild", {}}, [&] { *result = static_cast<std::uint32_t>(static_cast<BehaviorTreesProvider*>(self)->tickChild(node, index, deltaSeconds)); });
    }

    static HaylenResult resetChildEntry(void* self, uint64_t node, uint32_t index, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorTreesClient::kName, "resetChild", {}}, [&] { static_cast<BehaviorTreesProvider*>(self)->resetChild(node, index); });
    }

    static HaylenResult getNodeValueEntry(void* self, uint64_t node, HaylenString key, HaylenVariant* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorTreesClient::kName, "getNodeValue", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<BehaviorTreesProvider*>(self)->getNodeValue(node, haylen::core::ContractValues::fromC(key))); });
    }

    static HaylenResult setNodeValueEntry(void* self, uint64_t node, HaylenString key, HaylenVariant value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorTreesClient::kName, "setNodeValue", {}}, [&] { static_cast<BehaviorTreesProvider*>(self)->setNodeValue(node, haylen::core::ContractValues::fromC(key), haylen::core::ContractValues::fromC(value)); });
    }

    [[nodiscard]] static const HaylenAiBehaviorTreesTable& getTable() noexcept {
        static constexpr HaylenAiBehaviorTreesTable table{.create = &BehaviorTreesProvider::createEntry, .release = &BehaviorTreesProvider::releaseEntry, .tick = &BehaviorTreesProvider::tickEntry, .reset = &BehaviorTreesProvider::resetEntry, .getValue = &BehaviorTreesProvider::getValueEntry, .setValue = &BehaviorTreesProvider::setValueEntry, .tickChild = &BehaviorTreesProvider::tickChildEntry, .resetChild = &BehaviorTreesProvider::resetChildEntry, .getNodeValue = &BehaviorTreesProvider::getNodeValueEntry, .setNodeValue = &BehaviorTreesProvider::setNodeValueEntry};
        return table;
    }
};

} // namespace haylen::ai
