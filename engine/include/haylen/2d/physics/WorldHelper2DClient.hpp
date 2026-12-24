// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `556d3ccbe32fc89c7d0add85b2cbb26dd448cfd30ea3dae35de8d798ea722632`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::physics2d {

// The client of the interface `haylen.physics2d.WorldHelper2D`, which calls the table of its provider. A part of a plugin that acts on a world in its steps and keeps a state of its own besides the bodies and joints of the world, which the world joins to its saved state, its layout and its state hash, so a restore brings the helper back with the bodies and the steps after it run as they ran after the save.
class WorldHelper2DClient final {
  public:
    static constexpr std::string_view kName = "haylen.physics2d.WorldHelper2D";

    WorldHelper2DClient() = default;
    explicit WorldHelper2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics2DWorldHelper2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->saveState == nullptr) {
            return "the function \"saveState\"";
        }
        if (table->restoreState == nullptr) {
            return "the function \"restoreState\"";
        }
        if (table->hashLayout == nullptr) {
            return "the function \"hashLayout\"";
        }
        if (table->hashState == nullptr) {
            return "the function \"hashState\"";
        }
        return {};
    }

    void saveState(HaylenSink bytes) const noexcept {
        table->saveState(self, bytes);
    }

    [[nodiscard]] std::uint64_t restoreState(std::span<const std::byte> state) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->restoreState(self, haylen::core::ContractValues::toC(state), &result, failure.getError());
        failure.check(code, kName, "restoreState");
        return result;
    }

    [[nodiscard]] std::uint64_t hashLayout(std::uint64_t hash) const noexcept {
        return table->hashLayout(self, hash);
    }

    [[nodiscard]] std::uint64_t hashState(std::uint64_t hash) const noexcept {
        return table->hashState(self, hash);
    }

  private:
    const HaylenPhysics2DWorldHelper2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics2d
