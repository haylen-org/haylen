// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `ffbaba44976770b0c2690abddef4d0565e31f3752190a8b7999f8ffafdab4486`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNodes.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/BuildOutcome.hpp"

namespace haylen::nodes {

// The client of the service `haylen.nodes.Prefabs`, which calls the table of its provider. Builds the nodes of assets, such as `.prefab` files, models and the assets that `haylen.nodes.PrefabKinds` builds nodes from, in the trees that `haylen.nodes.Trees` names, at once or over frames. An instance saves only what it changed of its asset.
class PrefabsClient final {
  public:
    // A node that an instance changes and its prefab does not hold, such as one that an update of the app took away after a player saved the instance.
    struct Missing {
        static constexpr std::uint64_t kType = HAYLEN_NODES_PREFABS_MISSING_TYPE;
        static constexpr std::string_view kTypeName = "haylen.nodes.Prefabs.Missing";

        std::string_view prefab{};
        std::string_view instance{};
        std::string_view path{};
        haylen::core::Variant changes{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNodesPrefabsMissing toC(const Missing& value) {
            HaylenNodesPrefabsMissing result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.prefab = haylen::core::ContractValues::toC(value.prefab);
            result.instance = haylen::core::ContractValues::toC(value.instance);
            result.path = haylen::core::ContractValues::toC(value.path);
            result.changes = haylen::core::ContractValues::toC(value.changes);
            return result;
        }
        [[nodiscard]] static Missing fromC(const HaylenNodesPrefabsMissing& value) {
            Missing result;
            result.prefab = haylen::core::ContractValues::fromC(value.prefab);
            result.instance = haylen::core::ContractValues::fromC(value.instance);
            result.path = haylen::core::ContractValues::fromC(value.path);
            result.changes = haylen::core::ContractValues::fromC(value.changes);
            result.next = value.header.next;
            return result;
        }
    };

    // What to build and where.
    struct Instance {
        static constexpr std::uint64_t kType = HAYLEN_NODES_PREFABS_INSTANCE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.nodes.Prefabs.Instance";

        std::string_view path{};
        std::uint64_t parent{};
        haylen::core::Variant overrides{};
        HaylenCallback missing{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNodesPrefabsInstance toC(const Instance& value) {
            HaylenNodesPrefabsInstance result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.path = haylen::core::ContractValues::toC(value.path);
            result.parent = value.parent;
            result.overrides = haylen::core::ContractValues::toC(value.overrides);
            result.missing = value.missing;
            return result;
        }
        [[nodiscard]] static Instance fromC(const HaylenNodesPrefabsInstance& value) {
            Instance result;
            result.path = haylen::core::ContractValues::fromC(value.path);
            result.parent = value.parent;
            result.overrides = haylen::core::ContractValues::fromC(value.overrides);
            result.missing = value.missing;
            result.next = value.header.next;
            return result;
        }
    };

    // How a build over frames ended.
    struct Built {
        static constexpr std::uint64_t kType = HAYLEN_NODES_PREFABS_BUILT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.nodes.Prefabs.Built";

        HaylenHandle build{};
        BuildOutcome outcome{};
        std::uint64_t root{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNodesPrefabsBuilt toC(const Built& value) noexcept {
            HaylenNodesPrefabsBuilt result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.build = value.build;
            result.outcome = static_cast<std::uint32_t>(value.outcome);
            result.root = value.root;
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Built fromC(const HaylenNodesPrefabsBuilt& value) noexcept {
            Built result;
            result.build = value.build;
            result.outcome = static_cast<BuildOutcome>(value.outcome);
            result.root = value.root;
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.nodes.Prefabs";

    PrefabsClient() = default;
    explicit PrefabsClient(HaylenObject object) noexcept : table(static_cast<const HaylenNodesPrefabsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::uint64_t instantiate(std::uint64_t tree, const PrefabsClient::Instance& instance) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(instance.missing);
        });
        // clang-format on
        const HaylenNodesPrefabsInstance instanceValue = PrefabsClient::Instance::toC(instance);
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->instantiate(self, tree, &instanceValue, &result, failure.getError());
        failure.check(code, kName, "instantiate");
        return result;
    }

    [[nodiscard]] HaylenHandle instantiateAsync(std::uint64_t tree, const PrefabsClient::Instance& instance, HaylenOwner owner, HaylenCallback built) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(instance.missing);
            haylen::core::ContractArguments::release(built);
        });
        // clang-format on
        const HaylenNodesPrefabsInstance instanceValue = PrefabsClient::Instance::toC(instance);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->instantiateAsync(self, tree, &instanceValue, owner, built, &result, failure.getError());
        failure.check(code, kName, "instantiateAsync");
        return result;
    }

    void cancel(HaylenHandle build) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->cancel(self, build, failure.getError());
        failure.check(code, kName, "cancel");
    }

  private:
    const HaylenNodesPrefabsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::nodes
