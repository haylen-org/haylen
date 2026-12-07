#include "ui/components/buttons/MenuButton.hpp"

#include <optional>
#include <string>

#include <imgui.h>

#include "haylen/ui/Context.hpp"
#include "ui/components/ChoiceItem.hpp"
#include "ui/components/PopupList.hpp"

namespace haylen::ui {

void MenuButton::readMore(PropertyReader& reader) {
    ChoiceItem::readList(reader, "items", Invalidation::kLayout | Invalidation::kAccessibility, items);
}

void MenuButton::render(Context& context, const math::Rect& bounds) {
    if (drawButton(context, bounds)) {
        ImGui::OpenPopup("##menu");
    }

    if (const std::optional<std::string> picked = PopupList::draw(context, popup, "##menu", items, {}, bounds, bounds.width)) {
        context.playSound(Theme::Sound::Press);
        context.emit(*this, "select", {{"item", *picked}});
    }
}

} // namespace haylen::ui
