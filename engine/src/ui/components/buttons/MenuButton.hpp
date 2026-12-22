#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "ui/Popup.hpp"
#include "ui/components/ChoiceItem.hpp"
#include "ui/components/buttons/ButtonBase.hpp"

namespace haylen::ui {

class MenuButton final : public ButtonBase {
  public:
    // The item that the person picked in the menu.
    struct Selected {
        static constexpr std::string_view kName = "select";

        std::string item;

        static void describe(core::TypeBuilder<Selected>& type) {
            type.name("MenuButtonSelected").category(core::TypeDescriptor::Category::Event).field<&Selected::item>("item");
        }
    };

    static void describe(KindBuilder<MenuButton>& builder);

  protected:
    void writeDefaultStyle(Context& context, ComponentStyle& style) const override;
    void render(Context& context, const math::Rect2D& bounds) override;

  private:
    void readItems(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeItems(std::string_view name) const;

    std::vector<ChoiceItem> items;
    Popup popup{"##menu"};
};

} // namespace haylen::ui
