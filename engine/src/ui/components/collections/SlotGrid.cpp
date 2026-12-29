#include "ui/components/collections/SlotGrid.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <set>
#include <string_view>
#include <utility>

#include "haylen/core/JsonValidator.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/DragSession.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/PropertyWriter.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/DragAndDrop.hpp"

namespace haylen::ui {

void SlotGrid::describe(KindBuilder<SlotGrid>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    const core::TypeDescriptor::Flags animated{.animate = true, .inspect = true};
    builder.name("SlotGrid").parts({"item", "image", "count"});
    builder.event<Selected>().event<DragStarted>().event<Dropped>();
    builder.property<&SlotGrid::columns>("columns", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility, .minimum = 1, .maximum = 64, .flags = inspected});
    builder.property<&SlotGrid::slotSize>("slotSize", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = 1024.0, .flags = animated});
    builder.property<&SlotGrid::gap>("gap", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = 1024.0, .flags = {.inspect = true}});
    builder.custom<&SlotGrid::readSlots, &SlotGrid::writeSlots>("slots", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility});
    builder.property<&SlotGrid::selected>("selected", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .flags = inspected, .player = true});
}

void SlotGrid::readSlots(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    if (!PropertyReader::isList(*value)) {
        reader.fail(name, "must be a list");
    }

    std::vector<Slot> parsed;
    std::set<std::string, std::less<>> ids;
    for (const core::Json& entry : *value) {
        if (!entry.is_object() || !entry.contains("id") || !entry.at("id").is_string() || entry.at("id").get<std::string>().empty()) {
            reader.fail(name, "must hold objects with an id");
        }

        core::JsonValidator::requireKnownKeys(entry, {"id", "image", "count", "accessibilityLabel", "enabled"}, "\"slotGrid.slots\"");
        Slot slot{.id = entry.at("id").get<std::string>()};
        if (!ids.insert(slot.id).second) {
            reader.fail(name, "uses the slot id \"" + slot.id + "\" more than once");
        }

        if (const auto image = entry.find("image"); image != entry.end()) {
            if (!image->is_string()) {
                reader.fail(name, "has an image that is not a path");
            }

            slot.image = image->get<std::string>();
        }

        if (const auto count = entry.find("count"); count != entry.end()) {
            slot.count = TextValue::fromJson(*count, "slotGrid.slots.count");
        }

        if (const auto label = entry.find("accessibilityLabel"); label != entry.end()) {
            slot.accessibilityLabel = TextValue::fromJson(*label, "slotGrid.slots.accessibilityLabel");
        }

        if (const auto enabled = entry.find("enabled"); enabled != entry.end()) {
            if (!enabled->is_boolean()) {
                reader.fail(name, "has an \"enabled\" that is not \"true\" or \"false\"");
            }

            slot.enabled = enabled->get<bool>();
        }

        parsed.push_back(std::move(slot));
    }

    slots = std::move(parsed);
}

core::Json SlotGrid::writeSlots(std::string_view) const {
    core::Json list = core::Json::array();
    for (const Slot& slot : slots) {
        core::Json entry{{"id", slot.id}, {"image", slot.image}, {"count", PropertyWriter::toJson(slot.count)}, {"accessibilityLabel", PropertyWriter::toJson(slot.accessibilityLabel)}, {"enabled", slot.enabled}};
        list.push_back(std::move(entry));
    }

    return list;
}

float SlotGrid::getSlotSize(Context& context) const {
    return slotSize > 0.0F ? slotSize : context.getMetric(Theme::Metric::SlotSize);
}

float SlotGrid::getGap(Context& context) const {
    return gap.value_or(context.getMetric(Theme::Metric::ItemSpacing) * 0.5F);
}

math::Vec2 SlotGrid::measureContent(LayoutContext& layout, const Constraints&) {
    Context& context = layout.getContext();
    const float size = getSlotSize(context);
    const auto count = static_cast<int>(slots.size());
    const int across = std::min(columns, std::max(count, 1));
    const int rows = (count + columns - 1) / columns;
    return {size * static_cast<float>(across) + getGap(context) * static_cast<float>(across - 1), size * static_cast<float>(rows) + getGap(context) * static_cast<float>(std::max(rows - 1, 0))};
}

GestureInterest SlotGrid::getGestureInterest(const PointerEvent&) const {
    return {.tap = true, .dragSource = getCommon().draggable};
}

void SlotGrid::render(Context& context, const math::Rect2D& bounds) {
    if (!context.getDrag().isDragged()) {
        dragging.clear();
    }

    DragAndDrop::keepCarried(context, *this, slots);

    // The focus goes to the selected slot, or to the first slot that can take it.
    const bool focusing = takeFocusRequest();
    const auto target = std::ranges::find_if(slots, [this](const Slot& slot) { return slot.id == selected && slot.enabled; });
    const auto first = std::ranges::find_if(slots, [](const Slot& slot) { return slot.enabled; });
    const auto focusedSlot = target != slots.end() ? target : first;
    const std::string focused = focusing && focusedSlot != slots.end() ? focusedSlot->id : std::string();

    shown.begin();
    for (std::size_t index = 0; index < slots.size(); ++index) {
        drawSlot(context, index, getSlotArea(context, bounds, index), !focused.empty() && slots[index].id == focused);
    }

    // The item of a slot on its way to another place stays faint, which changes the paint once a drag or a carry starts or ends.
    if (const std::string_view lifted = DragAndDrop::findLeaving(context, *this); lifted != leavingSlot) {
        leavingSlot.assign(lifted);
        invalidatePaint();
    }
}

math::Rect2D SlotGrid::getSlotArea(Context& context, const math::Rect2D& bounds, std::size_t index) const {
    const float size = getSlotSize(context);
    const float spacing = getGap(context);
    const auto column = static_cast<float>(index % static_cast<std::size_t>(columns));
    const auto row = static_cast<float>(index / static_cast<std::size_t>(columns));
    return context.mirror({bounds.x + (size + spacing) * column, bounds.y + (size + spacing) * row, size, size}, bounds);
}

// The picture and the count of each slot paint with the node, and a disabled slot fades as the items of a disabled node do.
void SlotGrid::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    for (std::size_t index = 0; index < slots.size(); ++index) {
        const Slot& slot = slots[index];
        const math::Rect2D area = getSlotArea(context, paintContext.getContent(), index);
        const float shownShare = slot.enabled ? 1.0F : context.getMetric(Theme::Metric::DisabledOpacity);
        const float opacity = slot.id == leavingSlot ? shownShare * DragAndDrop::kLeavingOpacity : shownShare;
        if (opacity < 1.0F) {
            painter.pushOpacity(opacity);
        }

        paintItem(painter, context, slot, area);

        if (opacity < 1.0F) {
            painter.popOpacity();
        }
    }
}

void SlotGrid::paintItem(Painter& painter, Context& context, const Slot& slot, const math::Rect2D& area) {
    if (!slot.image.empty()) {
        const math::Rect2D picture = area.expanded(-area.width * 0.12F);
        painter.drawImage(context.getImage(slot.image, picture.getSize()), picture);
    }

    if (const std::string_view count = context.getText(slot.count); !count.empty()) {
        paintCount(painter, context, count, area);
    }
}

void SlotGrid::drawLifted(Context& context, const Slot& slot, const math::Rect2D& area) {
    context.beginDragLayer();
    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    DragAndDrop::paintLifted(painter, context, area, context.getMetric(Theme::Metric::ControlRadius));
    paintItem(painter, context, slot, area);
    context.play(list);
    context.endDragLayer();
}

// The surface of a slot follows the pointer, and the chosen slot keeps the selection.
void SlotGrid::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    for (std::size_t index = 0; index < slots.size(); ++index) {
        const Slot& slot = slots[index];
        const math::Rect2D area = getSlotArea(context, paintContext.getContent(), index);
        const bool chosen = slot.id == selected;
        const bool slotHovered = shown.getState(index).has(InteractionState::State::Hovered);
        const Theme::Surface surface = chosen || slotHovered ? Theme::Surface::SlotHighlighted : Theme::Surface::Slot;
        const Theme::Color hoverFill = slotHovered ? Theme::Color::BorderStrong : Theme::Color::Raised;
        const Theme::Color fill = chosen ? Theme::Color::Selection : hoverFill;
        if (!slot.enabled) {
            painter.pushOpacity(context.getMetric(Theme::Metric::DisabledOpacity));
        }

        Surfaces::draw(painter, context, surface, area, context.getColor(fill), context.getColor(chosen ? Theme::Color::Accent : Theme::Color::Border), context.getMetric(Theme::Metric::ControlRadius));

        if (!slot.enabled) {
            painter.popOpacity();
        }
    }
}

void SlotGrid::drawSlot(Context& context, std::size_t index, const math::Rect2D& area, bool focusTarget) {
    const Slot& slot = slots[index];
    const float radius = context.getMetric(Theme::Metric::ControlRadius);
    context.pushId(slot.id.c_str());
    context.beginDisabled(!slot.enabled);
    const Widgets::Interaction state = Widgets::interact(context, area, radius, "##slot");
    shown.show(index, state);
    context.nameItem(slot.id, area);
    const ItemStack::Id item = state.id;
    const bool activated = context.getFocus().isActivated(item);

    if (focusTarget) {
        Widgets::focusItem(context, state.id, state.bounds);
    }

    addPart(context, item, slot, area);

    const bool draggable = getCommon().draggable;
    const bool moves = draggable || !getCommon().accepts.empty();
    const DragAndDrop::Result moved = moves ? DragAndDrop::handle(context, *this, slot.id, slot.image, state.id, area) : DragAndDrop::Result{};
    if (moved.hovering) {
        DragAndDrop::drawMark(context, area, radius);
    }

    DragAndDrop::drawCarried(context, item, area);
    if (moved.lifted) {
        drawLifted(context, slot, area.translated(*moved.lifted));
    }

    context.endDisabled();
    context.popId();

    if (moved.dragged && dragging != slot.id) {
        dragging = slot.id;
        context.emit(*this, DragStarted{.item = slot.id});
    }

    if (moved.picked) {
        context.emit(*this, DragStarted{.item = slot.id});
    } else if (moved.dropped) {
        context.emit(*this, Dropped{.item = slot.id, .source = moved.dropped->first, .sourceItem = moved.dropped->second});
    } else if (state.clicked && !(draggable && activated)) {
        selected = slot.id;
        invalidatePaint();
        context.playSound(Theme::Sound::Press);
        context.emit(*this, Selected{.item = slot.id, .clicks = state.clicks});
    }
}

// The count sits on a dark pill in the end corner at the bottom of the slot, which keeps it readable over any picture, in the colors of tooltips, dark in every theme. A larger text scale grows the pill up to a share of the slot, so the picture still shows, and a count too long for the slot draws smaller.
void SlotGrid::paintCount(Painter& painter, Context& context, std::string_view count, const math::Rect2D& area) {
    const float inset = context.getMetric(Theme::Metric::BorderWidth) * 2.0F;
    const float paddingX = context.getMetric(Theme::Metric::BadgePaddingX) * 0.5F;
    const float paddingY = context.getMetric(Theme::Metric::BadgePaddingY);
    const math::Vec2 natural = Typography::measure(context, Theme::Font::Caption, count);
    const float unscaled = natural.y * context.getBaseFontSize(Theme::Font::Caption) / context.getFontSize(Theme::Font::Caption);
    const float tallest = std::max(area.height * kCountShare - paddingY * 2.0F, std::min(unscaled, natural.y));
    const float longest = std::max(1.0F, area.width - (inset + paddingX) * 2.0F);
    const float scale = std::min({1.0F, tallest / natural.y, longest / natural.x});
    text::Style style = Typography::getStyle(context, Theme::Font::Caption);
    style.size *= scale;
    style.color = context.getColor(Theme::Color::OnTooltip);
    const math::Vec2 text = Typography::layout(context, Theme::Font::Caption, count, style)->size;
    const float height = text.y + paddingY * 2.0F;
    const float width = std::max(height, text.x + paddingX * 2.0F);
    const math::Rect2D pill = context.mirror({area.getRight() - inset - width, area.getBottom() - inset - height, width, height}, area);
    Surfaces::fill(painter, pill, context.getColor(Theme::Color::Tooltip), height * 0.5F);
    Typography::drawLayout(painter, context, Theme::Font::Caption, count, style, pill.getCenter() - text * 0.5F);
}

void SlotGrid::addPart(Context& context, ItemStack::Id item, const Slot& slot, const math::Rect2D& area) const {
    if (!context.getAccessibility().isEnabled()) {
        return;
    }

    std::string& label = context.getFrameText();
    label.assign(context.getText(slot.accessibilityLabel));
    if (const std::string_view count = context.getText(slot.count); !count.empty()) {
        label.append(label.empty() ? "" : ", ").append(count);
    }

    const std::uint8_t states = (slot.id == selected ? platform::AccessibilityElement::Selected : 0) | (slot.enabled ? 0 : platform::AccessibilityElement::Disabled);
    context.getAccessibility().addPart(context, item, area, platform::AccessibilityElement::Role::Button, label, states);
}

bool SlotGrid::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::List;
    return true;
}

} // namespace haylen::ui
