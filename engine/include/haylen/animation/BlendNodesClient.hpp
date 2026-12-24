// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `89cd81d94d927bb14cd6b2b7847ebc0039e1ff31fbed0af139e0b9f28b68e378`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/animation/BlendNodeClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::animation {

// The client of the service `haylen.animation.BlendNodes`, which calls the table of its provider. The blend nodes that plugins add by name, which animators name with the layers that they blend.
class BlendNodesClient final {
  public:
    static constexpr std::string_view kName = "haylen.animation.BlendNodes";

    BlendNodesClient() = default;
    explicit BlendNodesClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimationBlendNodesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, BlendNodeClient node, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), node.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle node) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, node, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] BlendNodeClient find(std::string_view name) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->find(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "find");
        failure.requireWhole<BlendNodeClient>(result, kName, "find");
        return BlendNodeClient(result);
    }

  private:
    const HaylenAnimationBlendNodesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation
