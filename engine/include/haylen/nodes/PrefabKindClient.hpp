// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `64170af36a5131c53fa642baeb79235d3cc1b7aa8fba404127879d6d93f66286`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNodes.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::nodes {

// The client of the interface `haylen.nodes.PrefabKind`, which calls the table of its provider. A kind of prefab that a plugin adds for an asset type, such as the levels of an editor of its own, which builds nodes from an asset of the type. The engine builds the nodes of an asset once in a world of its own to learn them, so an instance saves only what it changed, and then once for each instance, so the kind makes the same nodes in the same order every time.
class PrefabKindClient final {
  public:
    // What the nodes come from.
    struct Source {
        std::string_view path{};
        haylen::core::Variant options{};
        HaylenInstance asset{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNodesPrefabKindSource toC(const Source& value) {
            HaylenNodesPrefabKindSource result{};
            result.header.type = HAYLEN_NODES_PREFAB_KIND_SOURCE_TYPE;
            result.header.next = value.next;
            result.path = haylen::core::ContractValues::toC(value.path);
            result.options = haylen::core::ContractValues::toC(value.options);
            result.asset = value.asset;
            return result;
        }
        [[nodiscard]] static Source fromC(const HaylenNodesPrefabKindSource& value) {
            Source result;
            result.path = haylen::core::ContractValues::fromC(value.path);
            result.options = haylen::core::ContractValues::fromC(value.options);
            result.asset = value.asset;
            result.next = value.header.next;
            return result;
        }
    };

    // Where the nodes go.
    struct Target {
        std::uint64_t tree{};
        std::uint64_t parent{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNodesPrefabKindTarget toC(const Target& value) noexcept {
            HaylenNodesPrefabKindTarget result{};
            result.header.type = HAYLEN_NODES_PREFAB_KIND_TARGET_TYPE;
            result.header.next = value.next;
            result.tree = value.tree;
            result.parent = value.parent;
            return result;
        }
        [[nodiscard]] static Target fromC(const HaylenNodesPrefabKindTarget& value) noexcept {
            Target result;
            result.tree = value.tree;
            result.parent = value.parent;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.nodes.PrefabKind";

    PrefabKindClient() = default;
    explicit PrefabKindClient(HaylenObject object) noexcept : table(static_cast<const HaylenNodesPrefabKindTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void check(const haylen::core::Variant& options) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->check(self, haylen::core::ContractValues::toC(options), failure.getError());
        failure.check(code, kName, "check");
    }

    [[nodiscard]] std::uint32_t getDimension(const PrefabKindClient::Source& source) const {
        const HaylenNodesPrefabKindSource sourceValue = PrefabKindClient::Source::toC(source);
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getDimension(self, &sourceValue, &result, failure.getError());
        failure.check(code, kName, "getDimension");
        return result;
    }

    [[nodiscard]] std::uint64_t build(const PrefabKindClient::Source& source, const PrefabKindClient::Target& target) const {
        const HaylenNodesPrefabKindSource sourceValue = PrefabKindClient::Source::toC(source);
        const HaylenNodesPrefabKindTarget targetValue = PrefabKindClient::Target::toC(target);
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->build(self, &sourceValue, &targetValue, &result, failure.getError());
        failure.check(code, kName, "build");
        return result;
    }

  private:
    const HaylenNodesPrefabKindTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::nodes
