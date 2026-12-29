// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `3ce3cdb572978d8d208c97de25954b240ba9130fa6cf632fbcbec2454ed4d816`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/nodes/WorldsClient.hpp"

namespace haylen::nodes {

// The base of an implementation of `haylen.nodes.Worlds`, whose object fills the table of the contract with the functions of the class.
class WorldsProvider {
  public:
    virtual ~WorldsProvider() = default;

    WorldsProvider(const WorldsProvider&) = delete;
    WorldsProvider& operator=(const WorldsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] WorldsClient getClient() noexcept {
        return WorldsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static WorldsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<WorldsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] WorldsClient getInner() const noexcept {
        return WorldsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const WorldsClient::Options& options) = 0;
    virtual void release(HaylenHandle world) = 0;
    [[nodiscard]] virtual std::uint64_t getTree(HaylenHandle world, std::uint32_t dimension) = 0;
    virtual void pause(HaylenHandle world) = 0;
    virtual void resume(HaylenHandle world) = 0;
    [[nodiscard]] virtual bool isPaused(HaylenHandle world) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle world) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;

  protected:
    WorldsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenNodesWorldsOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WorldsClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_NODES_WORLDS_OPTIONS_TYPE, "haylen.nodes.Worlds.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<WorldsProvider*>(self)->getKnownChains(), WorldsClient::kName, "create");
            *result = static_cast<WorldsProvider*>(self)->create(owner, WorldsClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle world, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WorldsClient::kName, "release", {}}, [&] { static_cast<WorldsProvider*>(self)->release(world); });
    }

    static HaylenResult getTreeEntry(void* self, HaylenHandle world, uint32_t dimension, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WorldsClient::kName, "getTree", {}}, [&] { *result = static_cast<WorldsProvider*>(self)->getTree(world, dimension); });
    }

    static HaylenResult pauseEntry(void* self, HaylenHandle world, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WorldsClient::kName, "pause", {}}, [&] { static_cast<WorldsProvider*>(self)->pause(world); });
    }

    static HaylenResult resumeEntry(void* self, HaylenHandle world, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WorldsClient::kName, "resume", {}}, [&] { static_cast<WorldsProvider*>(self)->resume(world); });
    }

    static HaylenResult isPausedEntry(void* self, HaylenHandle world, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WorldsClient::kName, "isPaused", {}}, [&] { *result = static_cast<WorldsProvider*>(self)->isPaused(world); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle world, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WorldsClient::kName, "getInstance", {}}, [&] { *result = static_cast<WorldsProvider*>(self)->getInstance(world); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WorldsClient::kName, "fromInstance", {}}, [&] { *result = static_cast<WorldsProvider*>(self)->fromInstance(instance, owner); });
    }

    [[nodiscard]] static const HaylenNodesWorldsTable& getTable() noexcept {
        static constexpr HaylenNodesWorldsTable table{.create = &WorldsProvider::createEntry, .release = &WorldsProvider::releaseEntry, .getTree = &WorldsProvider::getTreeEntry, .pause = &WorldsProvider::pauseEntry, .resume = &WorldsProvider::resumeEntry, .isPaused = &WorldsProvider::isPausedEntry, .getInstance = &WorldsProvider::getInstanceEntry, .fromInstance = &WorldsProvider::fromInstanceEntry};
        return table;
    }
};

} // namespace haylen::nodes
