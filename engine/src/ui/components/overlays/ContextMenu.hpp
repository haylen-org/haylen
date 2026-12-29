#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/input/GestureInterest.hpp"
#include "haylen/ui/input/PointerCoverage.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/Popup.hpp"
#include "ui/components/ChoiceItem.hpp"

namespace haylen::ui {

// A menu of items that opens over its one child: with a right click, a long press on a touch screen, `uiMenu` while the focus is inside the child, or the `open` command.
class ContextMenu final : public Component {
  public:
    // The item that the person picked in the menu.
    struct Selected {
        static constexpr std::string_view kName = "select";

        std::string item;

        static void describe(core::TypeBuilder<Selected>& type) {
            type.name("ContextMenuSelected").category(core::TypeDescriptor::Category::Event).field<&Selected::item>("item");
        }
    };

    static void describe(KindBuilder<ContextMenu>& builder);

    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return 1;
    }

    // The menu opens over any content, also a text or a picture that is no control, so its whole box takes the pointer.
    [[nodiscard]] PointerCoverage getPointerCoverage() const noexcept override {
        return PointerCoverage::Take;
    }

    // A finger held still on the content opens the menu.
    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;

    [[nodiscard]] bool opensMenu() const noexcept override {
        return true;
    }

    void command(Context& context, std::string_view name, const core::Json& arguments) override;

  protected:
    void writeDefaultStyle(Context& context, ComponentStyle& style) const override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void drawingStopped(Context&) override;

  private:
    void readItems(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeItems(std::string_view name) const;
    [[nodiscard]] std::optional<math::Vec2> findOpening(Context& context, const math::Rect2D& bounds, bool taken);

    std::vector<ChoiceItem> items;
    bool openRequested = false;
    math::Vec2 openedAt;
    Popup popup{"##context"};
};

} // namespace haylen::ui
