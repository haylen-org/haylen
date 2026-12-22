// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `59f2116d156c0d7eae6cf0a07db9aba12b80a8b65e1c7fd1523f7531d805e66b`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTweens.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/tweens/MotionFactoryClient.hpp"

namespace haylen::tweens {

// The client of the service `haylen.tweens.Motions`, which calls the table of its provider. The motions that plugins add by name, which a tween names in `motion` with its parameters, next to the motions of the engine, such as jumps, paths and shakes.
class MotionsClient final {
  public:
    static constexpr std::string_view kName = "haylen.tweens.Motions";

    MotionsClient() = default;
    explicit MotionsClient(HaylenObject object) noexcept : table(static_cast<const HaylenTweensMotionsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, MotionFactoryClient factory, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), factory.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle factory) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, factory, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenTweensMotionsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::tweens
