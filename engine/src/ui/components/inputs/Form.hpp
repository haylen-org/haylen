#pragma once

#include <string_view>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "ui/components/containers/Linear.hpp"

namespace haylen::ui {

// A column of fields that belong together, such as a sign in or an address, which the system fills together from its password and autofill services. A field of the form that the person submits sends the form, so the system offers to keep what its fields hold.
class Form final : public Linear {
  public:
    // The form that the person sent with the return key of one of its fields.
    struct Submitted {
        static constexpr std::string_view kName = "submit";

        static void describe(core::TypeBuilder<Submitted>& type) {
            type.name("FormSubmitted").category(core::TypeDescriptor::Category::Event);
        }
    };

    Form() : Linear(false) {}

    static void describe(KindBuilder<Form>& builder) {
        builder.name("Form").event<Submitted>();
        describeLinear(builder);
    }

  protected:
    void render(Context& context, const math::Rect2D& bounds) override;
};

} // namespace haylen::ui
