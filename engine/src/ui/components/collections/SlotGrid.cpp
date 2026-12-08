#include "ui/components/collections/SlotGrid.hpp"

#include <algorithm>
#include <set>
#include <utility>

#include <imgui.h>
#include <imgui_internal.h>

#include "haylen/core/JsonValidator.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/PropertyWriter.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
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
    builder.property<&SlotGrid::draggable>("draggable", {.flags = inspected});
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

        core::JsonValidator::requireKnownKeys(entry, {"id", "image", "count", "enabled"}, "\"slotGrid.slots\"");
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
        core::Json entry{{"id", slot.id}, {"image", slot.image}, {"count", PropertyWriter::toJson(slot.count)}, {"enabled", slot.enabled}};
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

void SlotGrid::render(Context& context, const math::Rect& bounds) {
    if (ImGui::GetDragDropPayload() == nullptr) {
        dragging.clear();
    }

    // The focus goes to the selected slot, or to the first slot that can take it.
    const bool focusing = takeFocusRequest();
    const auto target = std::ranges::find_if(slots, [this](const Slot& slot) { return slot.id == selected && slot.enabled; });
    const auto first = std::ranges::find_if(slots, [](const Slot& slot) { return slot.enabled; });
    const auto focusedSlot = target != slots.end() ? target : first;
    const std::string focused = focusing && focusedSlot != slots.end() ? focusedSlot->id : std::string();

    const float size = getSlotSize(context);
    const float spacing = getGap(context);
    for (std::size_t index = 0; index < slots.size(); ++index) {
        const auto column = static_cast<float>(index % static_cast<std::size_t>(columns));
        const auto row = static_cast<float>(index / static_cast<std::size_t>(columns));
        const math::Rect area = context.mirror({bounds.x + (size + spacing) * column, bounds.y + (size + spacing) * row, size, size}, bounds);
        drawSlot(context, slots[index], area, !focused.empty() && slots[index].id == focused);
    }
}

void SlotGrid::drawSlot(Context& context, const Slot& slot, const math::Rect& area, bool focusTarget) {
    const float radius = context.getMetric(Theme::Metric::ControlRadius);
    ImGui::PushID(slot.id.c_str());
    ImGui::BeginDisabled(!slot.enabled);
    const Widgets::Interaction state = Widgets::interact(context, area, radius, "##slot");
    const ImGuiID item = ImGui::GetItemID();
    const bool activated = GImGui->NavActivatePressedId == item;

    if (focusTarget) {
        Widgets::focusItem(context);
    }

    if (Widgets::isVisible(context, area)) {
        drawContent(context, slot, area, state.isHovered());
    }

    const DragAndDrop::Result moved = draggable ? DragAndDrop::handle(context, *this, slot.id, slot.image, area) : DragAndDrop::Result{};
    if (moved.hovering) {
        Surfaces::outline(context, area, context.getColor(Theme::Color::Accent), radius, context.getMetric(Theme::Metric::FocusWidth));
    }

    DragAndDrop::drawCarried(context, item, area);
    ImGui::EndDisabled();
    ImGui::PopID();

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
        context.playSound(Theme::Sound::Press);
        context.emit(*this, Selected{.item = slot.id});
    }
}

void SlotGrid::drawContent(Context& context, const Slot& slot, const math::Rect& area, bool slotHovered) const {
    const bool chosen = slot.id == selected;
    const Theme::Surface surface = chosen || slotHovered ? Theme::Surface::SlotHighlighted : Theme::Surface::Slot;
    const Theme::Color hoverFill = slotHovered ? Theme::Color::BorderStrong : Theme::Color::Raised;
    const Theme::Color fill = chosen ? Theme::Color::Selection : hoverFill;
    Surfaces::draw(context, surface, area, context.getColor(fill), context.getColor(chosen ? Theme::Color::Accent : Theme::Color::Border), context.getMetric(Theme::Metric::ControlRadius));
    const bool leaving = dragging == slot.id || (context.getFocus().getCarried() && context.getFocus().getCarried()->source == getId() && context.getFocus().getCarried()->item == slot.id);
    if (!slot.image.empty()) {
        const math::Rect picture = area.expanded(-area.width * 0.12F);
        Surfaces::drawImage(context, context.getImage(slot.image, picture.getSize()), picture, math::Color::white().withAlpha(leaving ? 0.35F : 1.0F));
    }

    if (const std::string_view count = context.getText(slot.count); !count.empty()) {
        drawCount(context, count, area);
    }
}

// The count sits on a dark pill in the end corner at the bottom of the slot, which keeps it readable over any picture, in the colors of tooltips, dark in every theme.
void SlotGrid::drawCount(Context& context, std::string_view count, const math::Rect& area) {
    const float inset = context.getMetric(Theme::Metric::BorderWidth) * 2.0F;
    const float paddingX = context.getMetric(Theme::Metric::BadgePaddingX) * 0.5F;
    const math::Vec2 text = Typography::measure(context, Theme::Font::Caption, count);
    const float height = text.y + context.getMetric(Theme::Metric::BadgePaddingY) * 2.0F;
    const float width = std::max(height, text.x + paddingX * 2.0F);
    const math::Rect pill = context.mirror({area.getRight() - inset - width, area.getBottom() - inset - height, width, height}, area);
    Surfaces::fill(context, pill, context.getColor(Theme::Color::Tooltip), height * 0.5F);
    Typography::drawAligned(context, Theme::Font::Caption, pill, context.getColor(Theme::Color::OnTooltip), count, Alignment::Center);
}

void SlotGrid::drawingStopped(Context& context) {
    DragAndDrop::dropCarriedFrom(context, *this);
}

bool SlotGrid::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::List;
    element.value.assign(selected);
    return true;
}

} // namespace haylen::ui
