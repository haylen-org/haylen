// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `9a323f5e8bde8ac40d82742eea2bf652063deafa77c8eeb4fcbe4c6c12c5eb57`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/animation/SkeletonModifier3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::animation3d {

// The client of the service `haylen.animation3d.SkeletonModifiers3D`, which calls the table of its provider. The kinds of skeleton modifiers that plugins add by name, which the `kind` of a description names beside those of the engine, such as `twoBone` and `lookAt`.
class SkeletonModifiers3DClient final {
  public:
    static constexpr std::string_view kName = "haylen.animation3d.SkeletonModifiers3D";

    SkeletonModifiers3DClient() = default;
    explicit SkeletonModifiers3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimation3DSkeletonModifiers3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, SkeletonModifier3DClient modifier, HaylenOwner owner) const {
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
    const HaylenAnimation3DSkeletonModifiers3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation3d
