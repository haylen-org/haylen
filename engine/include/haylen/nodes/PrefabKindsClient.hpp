// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `513a71f38ed98f805985dc3e961c685625bd5cbd7b9f3b69af67223d824b1832`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNodes.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/nodes/PrefabKindClient.hpp"

namespace haylen::nodes {

// The client of the service `haylen.nodes.PrefabKinds`, which calls the table of its provider. The kinds of assets that the key `prefab` of a description of nodes names, besides the `.prefab` files and the models of the engine. An asset of a kind goes wherever a prefab goes: in `haylen.nodes.Prefabs`, in saved scenes, inside other prefabs and in `tree:load` of scripts.
class PrefabKindsClient final {
  public:
    static constexpr std::string_view kName = "haylen.nodes.PrefabKinds";

    PrefabKindsClient() = default;
    explicit PrefabKindsClient(HaylenObject object) noexcept : table(static_cast<const HaylenNodesPrefabKindsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view assetType, PrefabKindClient kind, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(assetType), kind.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle kind) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, kind, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenNodesPrefabKindsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::nodes
