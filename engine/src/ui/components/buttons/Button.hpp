#pragma once

#include <string_view>

#include "haylen/math/Rect.hpp"
#include "ui/components/buttons/ButtonBase.hpp"

namespace haylen::ui {

class Button final : public ButtonBase {
  public:
    // The press of the button, which the person finished over it.
    struct Clicked {
        static constexpr std::string_view kName = "click";

        static void describe(core::TypeBuilder<Clicked>& type) {
            type.name("ButtonClicked").category(core::TypeDescriptor::Category::Event);
        }
    };

    static void describe(KindBuilder<Button>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    void render(Context& context, const math::Rect& bounds) override;
    [[nodiscard]] bool isButtonChecked() const noexcept override {
        return checked;
    }

  private:
    bool checked = false;
};

} // namespace haylen::ui
