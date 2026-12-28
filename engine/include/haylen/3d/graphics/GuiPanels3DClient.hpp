// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `98a90eae5ddea4975ecc781ce1d6d814ffa1dea4ea67577aaa90e7bfb8a2de64`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The client of the service `haylen.graphics3d.GuiPanels3D`, which calls the table of its provider. The panels of 3D worlds that show GUIs, such as the screen of a machine or a menu in the room of the player. A panel is the component `guiPanel3d` of a node, which `haylen.nodes.Trees` adds with its size in meters and moves with its node, and its GUIs mount on the surface of the panel through `haylen.ui.Guis`. The panel hands its surface the pointers that the camera of the view and the hands of XR aim at it.
class GuiPanels3DClient final {
  public:
    // Where a ray meets a panel.
    struct Hit {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_GUI_PANELS3D_HIT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.GuiPanels3D.Hit";

        bool hit{};
        haylen::math::Vec2 point{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DGuiPanels3DHit toC(const Hit& value) noexcept {
            HaylenGraphics3DGuiPanels3DHit result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.hit = value.hit;
            result.point = haylen::core::ContractValues::toC(value.point);
            return result;
        }
        [[nodiscard]] static Hit fromC(const HaylenGraphics3DGuiPanels3DHit& value) noexcept {
            Hit result;
            result.hit = value.hit;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics3d.GuiPanels3D";

    GuiPanels3DClient() = default;
    explicit GuiPanels3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DGuiPanels3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle getSurface(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getSurface(self, tree, node, owner, &result, failure.getError());
        failure.check(code, kName, "getSurface");
        return result;
    }

    [[nodiscard]] GuiPanels3DClient::Hit findPoint(std::uint64_t tree, std::uint64_t node, haylen::math::Vec3 origin, haylen::math::Vec3 direction) const {
        HaylenGraphics3DGuiPanels3DHit result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findPoint(self, tree, node, haylen::core::ContractValues::toC(origin), haylen::core::ContractValues::toC(direction), &result, failure.getError());
        failure.check(code, kName, "findPoint");
        return GuiPanels3DClient::Hit::fromC(result);
    }

    [[nodiscard]] haylen::math::Vec3 getWorldPoint(std::uint64_t tree, std::uint64_t node, haylen::math::Vec2 point) const {
        HaylenVec3 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getWorldPoint(self, tree, node, haylen::core::ContractValues::toC(point), &result, failure.getError());
        failure.check(code, kName, "getWorldPoint");
        return haylen::core::ContractValues::fromC(result);
    }

  private:
    const HaylenGraphics3DGuiPanels3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d
