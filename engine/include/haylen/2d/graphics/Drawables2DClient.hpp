// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `22c968cc5a859180b5a1a68576c5f47317049f5acde94dfe80a848d283dc0ceb`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/2d/graphics/Canvases2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics2d {

// The client of the service `haylen.graphics2d.Drawables2D`, which calls the table of its provider. What the 2D nodes of a tree show through the components of plugins, such as the character of a runtime of skeletons that stands between the sprites of the app. A component type of `haylen.nodes.ComponentTypes` in the group `drawable2d` shows the draw list that its plugin gives each component. The plugin records the list when what it shows changes, and the tree replays it in the order of its nodes, under their transforms and colors, so no frame calls the plugin to draw.
class Drawables2DClient final {
  public:
    // What a component shows. A plugin starts from the values of `getDefaultDrawing` and changes what it needs.
    struct Drawing {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_DRAWABLES2D_DRAWING_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.Drawables2D.Drawing";

        HaylenHandle list{};
        haylen::math::Rect2D content{};
        haylen::math::Rect2D drawn{};
        Canvases2DClient::Order order{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DDrawables2DDrawing toC(const Drawing& value) noexcept {
            HaylenGraphics2DDrawables2DDrawing result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.list = value.list;
            result.content = haylen::core::ContractValues::toC(value.content);
            result.drawn = haylen::core::ContractValues::toC(value.drawn);
            result.order = Canvases2DClient::Order::toC(value.order);
            return result;
        }
        [[nodiscard]] static Drawing fromC(const HaylenGraphics2DDrawables2DDrawing& value) noexcept {
            Drawing result;
            result.list = value.list;
            result.content = haylen::core::ContractValues::fromC(value.content);
            result.drawn = haylen::core::ContractValues::fromC(value.drawn);
            result.order = Canvases2DClient::Order::fromC(value.order);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics2d.Drawables2D";

    Drawables2DClient() = default;
    explicit Drawables2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics2DDrawables2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] Drawables2DClient::Drawing getDefaultDrawing() const noexcept {
        HaylenGraphics2DDrawables2DDrawing result{};
        table->getDefaultDrawing(self, &result);
        return Drawables2DClient::Drawing::fromC(result);
    }

    void setDrawing(HaylenInstance component, const Drawables2DClient::Drawing& drawing) const {
        const HaylenGraphics2DDrawables2DDrawing drawingValue = Drawables2DClient::Drawing::toC(drawing);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setDrawing(self, component, &drawingValue, failure.getError());
        failure.check(code, kName, "setDrawing");
    }

  private:
    const HaylenGraphics2DDrawables2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics2d
