#include "ui/components/buttons/MenuButton.hpp"

#include <optional>
#include <string>

#include <imgui.h>

#include "haylen/ui/Context.hpp"
#include "ui/components/ChoiceItem.hpp"
#include "ui/components/PopupList.hpp"

namespace haylen::ui {

void MenuButton::describe(KindBuilder<MenuButton>& builder) {
    builder.name("MenuButton").parts({"surface", "label", "icon", "item"}).states({"open"}).event<Selected>();
    describeButton(builder);
    builder.custom<&MenuButton::readItems, &MenuButton::writeItems>("items", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility});
}

void MenuButton::readItems(PropertyReader& reader, std::string_view name, Invalidation what) {
    ChoiceItem::readList(reader, name, what, items);
}

core::Json MenuButton::writeItems(std::string_view) const {
    return ChoiceItem::writeList(items);
}

void MenuButton::render(Context& context, const math::Rect& bounds) {
    if (pressButton(context, bounds)) {
        ImGui::OpenPopup("##menu");
    }

    if (const std::optional<std::string> picked = PopupList::draw(context, popup, "##menu", items, {}, bounds, bounds.width)) {
        context.playSound(Theme::Sound::Press);
        context.emit(*this, Selected{.item = *picked});
    }
}

} // namespace haylen::ui
