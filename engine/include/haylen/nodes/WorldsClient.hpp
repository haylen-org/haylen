// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `abb18027045939710b6ee9727a4def6d2f622665edce2f983fdaff6bc375690a`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNodes.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::nodes {

// The client of the service `haylen.nodes.Worlds`, which calls the table of its provider. The worlds that plugins make beside those of the scenes, each with a tree of 2D nodes and one of 3D nodes, such as the world of a view that shows a scene of its own. The world of a scene answers its trees through `getTree` of `haylen.scenes.Scenes`.
class WorldsClient final {
  public:
    // How a world starts.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_NODES_WORLDS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.nodes.Worlds.Options";

        bool paused{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNodesWorldsOptions toC(const Options& value) noexcept {
            HaylenNodesWorldsOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.paused = value.paused;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenNodesWorldsOptions& value) noexcept {
            Options result;
            result.paused = value.paused;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.nodes.Worlds";

    WorldsClient() = default;
    explicit WorldsClient(HaylenObject object) noexcept : table(static_cast<const HaylenNodesWorldsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const WorldsClient::Options& options) const {
        const HaylenNodesWorldsOptions optionsValue = WorldsClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void release(HaylenHandle world) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, world, failure.getError());
        failure.check(code, kName, "release");
    }

    [[nodiscard]] std::uint64_t getTree(HaylenHandle world, std::uint32_t dimension) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTree(self, world, dimension, &result, failure.getError());
        failure.check(code, kName, "getTree");
        return result;
    }

    void pause(HaylenHandle world) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pause(self, world, failure.getError());
        failure.check(code, kName, "pause");
    }

    void resume(HaylenHandle world) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->resume(self, world, failure.getError());
        failure.check(code, kName, "resume");
    }

    [[nodiscard]] bool isPaused(HaylenHandle world) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->isPaused(self, world, &result, failure.getError());
        failure.check(code, kName, "isPaused");
        return result;
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, world, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, owner, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return result;
    }

  private:
    const HaylenNodesWorldsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::nodes
