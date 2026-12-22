// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `ab975a1020c89fbdaae4996761b4d88198576779591ba537cdea37f520177970`.
#pragma once

#include <cstddef>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics3d {

// The client of the service `haylen.graphics3d.ToneMappings3D`, which calls the table of its provider. The tone mappings that plugins add, each a shader that maps the light of the views whose cameras name it to the colors of the display.
class ToneMappings3DClient final {
  public:
    static constexpr std::string_view kName = "haylen.graphics3d.ToneMappings3D";

    ToneMappings3DClient() = default;
    explicit ToneMappings3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DToneMappings3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, std::span<const std::byte> shader, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), haylen::core::ContractValues::toC(shader), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle toneMapping) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, toneMapping, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenGraphics3DToneMappings3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d
