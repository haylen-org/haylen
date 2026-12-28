// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `a1b05a8146b3363d10a226c136aa99a16fd5269402945b109423401e534a5f4b`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::graphics3d {

// The client of the interface `haylen.graphics3d.PickSource3D`, which calls the table of its provider. A source of picks of a plugin, which places the instances that the plugin moves by itself. Every function runs on the frame thread, and only in development, while the inspector picks or shows a selection.
class PickSource3DClient final {
  public:
    // Where an instance stands.
    struct Placement {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_PICK_SOURCE3D_PLACEMENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.PickSource3D.Placement";

        bool placed{};
        bool movable{};
        haylen::math::Mat4 transform{};
        haylen::math::Mat4 parent{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DPickSource3DPlacement toC(const Placement& value) noexcept {
            HaylenGraphics3DPickSource3DPlacement result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.placed = value.placed;
            result.movable = value.movable;
            result.transform = haylen::core::ContractValues::toC(value.transform);
            result.parent = haylen::core::ContractValues::toC(value.parent);
            return result;
        }
        [[nodiscard]] static Placement fromC(const HaylenGraphics3DPickSource3DPlacement& value) noexcept {
            Placement result;
            result.placed = value.placed;
            result.movable = value.movable;
            result.transform = haylen::core::ContractValues::fromC(value.transform);
            result.parent = haylen::core::ContractValues::fromC(value.parent);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics3d.PickSource3D";

    PickSource3DClient() = default;
    explicit PickSource3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DPickSource3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->place == nullptr) {
            return "the function \"place\"";
        }
        if (table->move == nullptr) {
            return "the function \"move\"";
        }
        return {};
    }

    [[nodiscard]] PickSource3DClient::Placement place(HaylenHandle instance) const {
        HaylenGraphics3DPickSource3DPlacement result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->place(self, instance, &result, failure.getError());
        failure.check(code, kName, "place");
        return PickSource3DClient::Placement::fromC(result);
    }

    void move(HaylenHandle instance, const haylen::math::Mat4& transform) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->move(self, instance, haylen::core::ContractValues::toC(transform), failure.getError());
        failure.check(code, kName, "move");
    }

  private:
    const HaylenGraphics3DPickSource3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d
