#include "ui/components/PopupList.hpp"

#include <algorithm>
#include <array>

#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Popup.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/collections/ListRow.hpp"

namespace haylen::ui {

// The menu keeps the theme menu padding around its rows, so with the width of its anchor it lines up with it, and the rows round their corners in parallel with the corners of the menu.
std::optional<std::string> PopupList::draw(Context& context, Popup& popup, const std::vector<ChoiceItem>& items, std::string_view current, const math::Rect2D& anchor, float minimumWidth) {
    const float padding = context.getMetric(Theme::Metric::MenuPadding);
    const float height = getRowHeight(context, std::ranges::any_of(items, [](const ChoiceItem& item) { return !item.caption.isEmpty(); }));
    const float width = std::max(minimumWidth - padding * 2.0F, measureWidth(context, items));
    const std::optional<math::Rect2D> box = popup.begin(context, padding, {width, height * static_cast<float>(items.size())}, anchor, minimumWidth);
    if (!box) {
        return std::nullopt;
    }

    // The menu takes the pointer around its rows too, so a press between them never reaches what lies under the menu.
    context.blockPointer(popup.getFrame());

    // Screen readers read the rows as the items of a menu that holds them.
    AccessibilityTree& accessibility = context.getAccessibility();
    accessibility.beginGroup(context, context.getId("##menu"), popup.getFrame(), platform::AccessibilityElement::Role::Menu, {});

    // The rows record again every frame the menu shows, in the coordinates of the menu, and a disabled row fades as a disabled item does.
    const float rowRadius = Surfaces::getInnerRadius(context.getMetric(Theme::Metric::PanelRadius), padding);
    const std::array<float, 4> radii = Surfaces::getRadii(rowRadius);
    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    const std::optional<math::Rect2D> clip = context.getClip();
    std::optional<std::string> picked;
    for (std::size_t index = 0; index < items.size(); ++index) {
        const ChoiceItem& item = items[index];
        const math::Rect2D row{box->x, box->y + height * static_cast<float>(index), box->width, height};
        context.pushId(item.id.c_str());
        context.beginDisabled(!item.enabled);
        const Widgets::Interaction state = ListRow::interact(context, row, rowRadius);
        accessibility.addPart(context, state.id, row, platform::AccessibilityElement::Role::MenuItem, context.getText(item.text), (item.id == current ? platform::AccessibilityElement::Selected : 0) | (item.enabled ? 0 : platform::AccessibilityElement::Disabled));

        if (item.id == current && popup.isAppearing()) {
            Widgets::focusItem(context, state.id, state.bounds);
        }

        // The rows of a long menu that lie outside its frame draw nothing.
        if (!clip || row.intersects(*clip)) {
            paintRow(painter, context, row, item, state.state, item.id == current, radii);
        }

        context.endDisabled();
        context.popId();

        if (state.clicked) {
            picked = item.id;
        }
    }

    accessibility.endGroup();
    context.play(list);

    popup.end(context);
    if (picked) {
        popup.close(context);
    }

    return picked;
}

void PopupList::paintRow(Painter& painter, Context& context, const math::Rect2D& row, const ChoiceItem& item, InteractionState state, bool selected, const std::array<float, 4>& radii) {
    if (!item.enabled) {
        painter.pushOpacity(context.getMetric(Theme::Metric::DisabledOpacity));
    }

    ListRow::paintHighlight(painter, context, row, state, selected, radii);
    ListRow::paintContent(painter, context, row, item);

    if (!item.enabled) {
        painter.popOpacity();
    }
}

// A row is a touch target as tall as a button at least, so a finger picks one as surely as it presses a control.
float PopupList::getRowHeight(Context& context, bool captioned) {
    const float grown = captioned ? context.getLineGrowth(Theme::Font::Caption) : 0.0F;
    return grown + std::max(context.getMetric(Theme::Metric::ListRowHeight) * 0.75F, context.getMetric(Theme::Metric::ControlHeight));
}

float PopupList::measureWidth(Context& context, const std::vector<ChoiceItem>& items) {
    float widest = 0.0F;
    for (const ChoiceItem& item : items) {
        widest = std::max(widest, ListRow::measure(context, item));
    }

    return widest;
}

} // namespace haylen::ui
