// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `076848642e6e777aa168aa9ea20f0d48efa3a13b6392e934e7be6e92c262756a`.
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

    void fillRect(math::Rect2D bounds, float radius, math::Color color) const noexcept {
        table->fillRect(self, core::ContractValues::toC(bounds), radius, core::ContractValues::toC(color));
    }

    void strokeRect(math::Rect2D bounds, float radius, float width, math::Color color) const noexcept {
        table->strokeRect(self, core::ContractValues::toC(bounds), radius, width, core::ContractValues::toC(color));
    }

    void fillCircle(math::Vec2 center, float radius, math::Color color) const noexcept {
        table->fillCircle(self, core::ContractValues::toC(center), radius, core::ContractValues::toC(color));
    }

    void drawLine(math::Vec2 from, math::Vec2 to, float width, math::Color color) const noexcept {
        table->drawLine(self, core::ContractValues::toC(from), core::ContractValues::toC(to), width, core::ContractValues::toC(color));
    }

    void drawText(math::Rect2D bounds, std::string_view text, math::Color color) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->drawText(self, core::ContractValues::toC(bounds), core::ContractValues::toC(text), core::ContractValues::toC(color), failure.getError());
        failure.check(code, kName, "drawText");
    }

    void drawImage(std::string_view path, math::Rect2D bounds, math::Color tint) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->drawImage(self, core::ContractValues::toC(path), core::ContractValues::toC(bounds), core::ContractValues::toC(tint), failure.getError());
        failure.check(code, kName, "drawImage");
    }

    void pushClip(math::Rect2D bounds, float radius) const noexcept {
        table->pushClip(self, core::ContractValues::toC(bounds), radius);
    }

    void popClip() const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->popClip(self, failure.getError());
        failure.check(code, kName, "popClip");
    }

  private:
    const HaylenUiPainterTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
