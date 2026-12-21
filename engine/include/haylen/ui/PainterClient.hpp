// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `8410ee2374d57a102676ce3e9270ad1ba83d58b140681ebea347c18c3dc99f77`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::ui {

// The client of the interface `haylen.ui.Painter`, which calls the table of its provider. What a kind of node or a layer of a plugin draws with, in units of the UI, which the UI hands it for the duration of the call that paints. The UI records what it draws and replays it in the place of the node or the layer, inside the clips of the areas that scroll around it.
class PainterClient final {
  public:
    static constexpr std::string_view kName = "haylen.ui.Painter";

    PainterClient() = default;
    explicit PainterClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiPainterTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void fillRect(haylen::math::Rect2D bounds, float radius, haylen::math::Color color) const noexcept {
        table->fillRect(self, haylen::core::ContractValues::toC(bounds), radius, haylen::core::ContractValues::toC(color));
    }

    void strokeRect(haylen::math::Rect2D bounds, float radius, float width, haylen::math::Color color) const noexcept {
        table->strokeRect(self, haylen::core::ContractValues::toC(bounds), radius, width, haylen::core::ContractValues::toC(color));
    }

    void fillCircle(haylen::math::Vec2 center, float radius, haylen::math::Color color) const noexcept {
        table->fillCircle(self, haylen::core::ContractValues::toC(center), radius, haylen::core::ContractValues::toC(color));
    }

    void drawLine(haylen::math::Vec2 from, haylen::math::Vec2 to, float width, haylen::math::Color color) const noexcept {
        table->drawLine(self, haylen::core::ContractValues::toC(from), haylen::core::ContractValues::toC(to), width, haylen::core::ContractValues::toC(color));
    }

    void drawText(haylen::math::Rect2D bounds, std::string_view text, haylen::math::Color color) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->drawText(self, haylen::core::ContractValues::toC(bounds), haylen::core::ContractValues::toC(text), haylen::core::ContractValues::toC(color), failure.getError());
        failure.check(code, kName, "drawText");
    }

    void drawImage(std::string_view path, haylen::math::Rect2D bounds, haylen::math::Color tint) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->drawImage(self, haylen::core::ContractValues::toC(path), haylen::core::ContractValues::toC(bounds), haylen::core::ContractValues::toC(tint), failure.getError());
        failure.check(code, kName, "drawImage");
    }

    void pushClip(haylen::math::Rect2D bounds, float radius) const noexcept {
        table->pushClip(self, haylen::core::ContractValues::toC(bounds), radius);
    }

    void popClip() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->popClip(self, failure.getError());
        failure.check(code, kName, "popClip");
    }

  private:
    const HaylenUiPainterTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
