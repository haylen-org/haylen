#include "ui/components/buttons/MenuButton.hpp"

#include <optional>
#include <string>

#include "haylen/ui/Context.hpp"
#include "ui/components/ChoiceItem.hpp"
#include "ui/components/PopupList.hpp"

namespace haylen::ui {

void MenuButton::describe(KindBuilder<MenuButton>& builder) {
    builder.name("MenuButton").parts({"icon", "label", "item", "popup"}).states({"open"}).event<Selected>().event<Opened>().event<Closed>();
    describeButton(builder);
    builder.custom<&MenuButton::readItems, &MenuButton::writeItems>("items", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility});
}

void MenuButton::readItems(PropertyReader& reader, std::string_view name, Invalidation what) {
    ChoiceItem::readList(reader, name, what, items);
}

core::Json MenuButton::writeItems(std::string_view) const {
    return ChoiceItem::writeList(items);
}

void MenuButton::render(Context& context, const math::Rect2D&) {
    if (pressButton(context) > 0) {
        popup.open(context);
    }

    if (const std::optional<std::string> picked = PopupList::draw(context, popup, items, {}, getBounds(), getBounds().width)) {
        context.playSound(Theme::Sound::Press);
        context.emit(*this, Selected{.item = *picked});
    }
}

void MenuButton::writeDefaultStyle(Context& context, ComponentStyle& style) const {
    ButtonBase::writeDefaultStyle(context, style);
    Popup::writeDefaultStyle(context, style);
}

} // namespace haylen::ui
