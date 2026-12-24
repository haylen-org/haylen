// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `6297bf376503f81e29c30f35ccc7b2f13bca0a586617836788f9581bf4960695`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/2d/animation/SkeletonModifier2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::animation2d {

// The client of the service `haylen.animation2d.SkeletonModifiers2D`, which calls the table of its provider. The kinds of skeleton modifiers that plugins add by name, which the `kind` of a description names beside those of the scripts of the app. The engine adds none of its own, since the inverse kinematics of 2D is a constraint of the skeleton.
class SkeletonModifiers2DClient final {
  public:
    static constexpr std::string_view kName = "haylen.animation2d.SkeletonModifiers2D";

    SkeletonModifiers2DClient() = default;
    explicit SkeletonModifiers2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimation2DSkeletonModifiers2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, SkeletonModifier2DClient modifier, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), modifier.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle modifier) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, modifier, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenAnimation2DSkeletonModifiers2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation2d
