#pragma once

#include <string_view>

#include "haylen/math/Rect2D.hpp"
#include "ui/components/buttons/ButtonBase.hpp"

namespace haylen::ui {

class Button final : public ButtonBase {
  public:
    // The press of the button, which the person finished over it, and how many quick clicks in one place it ends, 2 for a double click.
    struct Clicked {
        static constexpr std::string_view kName = "click";

        int clicks = 1;

        static void describe(core::TypeBuilder<Clicked>& type) {
            type.name("ButtonClicked").category(core::TypeDescriptor::Category::Event).field<&Clicked::clicks>("clicks");
        }
    };

    static void describe(KindBuilder<Button>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    void render(Context& context, const math::Rect2D& bounds) override;

  private:
    bool checked = false;
};

} // namespace haylen::ui
