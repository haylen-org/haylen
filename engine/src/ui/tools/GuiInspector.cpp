#include "haylen/ui/tools/GuiInspector.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <span>
#include <string>
#include <tuple>

#include "core/VariantJson.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/KindEvent.hpp"
#include "haylen/ui/NodeEvent.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"
#include "haylen/ui/style/PartStyle.hpp"
#include "ui/motion/MotionSet.hpp"
#include "ui/style/StyleResolver.hpp"
#include "ui/style/StyleWriter.hpp"

namespace haylen::ui {

// A node that drew in the frame in progress, or in the last frame once it ended, lies in the record of that frame, and one that did not draw yet lies in the record before.
void GuiInspector::collectNodes(Context& context, const Gui& gui, std::vector<Node>& out) const {
    std::vector<const Drawn*> records;
    records.reserve(recording.size() + recorded.size());
    for (const std::vector<Drawn>* record : {&recorded, &recording}) {
        for (const Drawn& drawn : *record) {
            records.push_back(&drawn);
        }
    }

    std::ranges::sort(records, isBefore);
    out.clear();
    collectNode(context, gui.getRoot(), 0, records, out);
}

void GuiInspector::collectNode(Context& context, const Component& node, std::size_t depth, std::span<const Drawn* const> records, std::vector<Node>& out) {
    const Component::CommonProperties& common = node.getCommon();
    const bool writing = node.pushWriting(context);
    const int pushed = pushTheme(context, node);
    Node& entry = out.emplace_back();
    entry.depth = depth;
    entry.kind = node.getKind();
    entry.id = node.getId();
    entry.bounds = node.getBounds();
    entry.margin = node.getMargin(context.isRightToLeft());
    entry.padding = node.getContentPadding(context);
    entry.states = node.getInteraction();
    entry.visible = common.visible;
    entry.enabled = node.isEnabled();
    if (const LayoutCache::Measure* measure = node.layoutCache.getLast()) {
        entry.constraints = measure->constraints;
        entry.measured = measure->size;
    }

    if (const Drawn* drawn = findDrawn(records, node)) {
        entry.clip = drawn->clip;
    }

    node.describeInspection(entry.details);

    for (const auto& child : node.getChildren()) {
        collectNode(context, *child, depth + 1, records, out);
    }

    Component::popStyles(context, pushed);

    if (writing) {
        context.popWriting();
    }
}

int GuiInspector::pushTheme(Context& context, const Component& node) {
    int pushed = 0;
    const Component::CommonProperties& common = node.getCommon();
    if (!common.theme.empty()) {
        context.pushStyle(common.theme, nullptr, false);
        ++pushed;
    }

    const ComponentStyle defaults;
    const StyleResolver::Layers layers(defaults, node.getKindDescriptor(), context.getTheme(), common.variant, common.classes, common.style.get());
    // clang-format off
    layers.visitRoles([&](const std::shared_ptr<const Style>& roles) {
        context.pushStyle({}, roles.get(), false);
        ++pushed;
    });
    // clang-format on
    return pushed;
}

// The style resolves under the themes and roles that the nodes around the node push, so the layers and the defaults of its kind read the theme the node draws in.
GuiInspector::NodeStyle GuiInspector::inspectStyle(Context& context, const Component& node) {
    std::vector<const Component*> around;
    for (const Component* level = &node; level != nullptr; level = level->parent) {
        around.push_back(level);
    }

    int pushed = 0;
    for (auto level = around.rbegin(); level != around.rend(); ++level) {
        pushed += pushTheme(context, **level);
    }

    NodeStyle style{.key = node.styleKey.getName()};
    collectStyleValues(context, node, {}, style.values);
    for (const std::string& part : node.getKindDescriptor().getParts()) {
        collectStyleValues(context, node, part, style.values);
    }

    Component::popStyles(context, pushed);
    markApplied(style.values);
    if (node.motions == nullptr) {
        return style;
    }

    std::vector<MotionSet::Moving> moving;
    node.motions->collectMoving(node, moving);
    const std::span<const std::string> parts = node.getKindDescriptor().getParts();
    const std::span<const StyleProperty> declared = node.getKindDescriptor().getStyleProperties();
    for (const MotionSet::Moving& entry : moving) {
        const std::string part = entry.part == 0 || entry.part > parts.size() ? std::string() : parts[entry.part - 1];
        const std::string property = entry.styleProperty ? declared[*entry.styleProperty].name : std::string(core::EnumNames<Transition::Property>::name(entry.property));
        style.motions.push_back({.part = part, .property = property, .transition = entry.transition, .elapsed = entry.elapsed});
    }

    return style;
}

// Every layer gives its base values and then those of each of its blocks whose states and conditions the node holds, in the order the resolver applies them.
void GuiInspector::collectStyleValues(Context& context, const Component& node, std::string_view part, std::vector<StyleValue>& out) {
    ComponentStyle defaults;
    node.writeDefaultStyle(context, defaults);
    const Component::CommonProperties& common = node.getCommon();
    const StyleResolver::Layers layers(defaults, node.getKindDescriptor(), context.getTheme(), common.variant, common.classes, common.style.get());
    const StyleKey key = node.styleKey;

    // clang-format off
    layers.visitNamed([&](const ComponentStyle& style, StyleLayer layer, std::string_view name) {
        const PartStyle* values = part.empty() ? &style.getNode() : style.findPart(part);
        if (values == nullptr) {
            return;
        }

        const StyleValue origin{.part = std::string(part), .layer = layer, .name = std::string(name)};
        addStyleBlock(values->getBase(), origin, out);
        for (const auto& [blockKey, block] : values->getBlocks()) {
            if (key.contains(blockKey)) {
                addStyleBlock(block, {.part = origin.part, .layer = layer, .name = origin.name, .block = blockKey.getName()}, out);
            }
        }
    });
    // clang-format on
}

void GuiInspector::addStyleBlock(const StyleBlock& block, const StyleValue& origin, std::vector<StyleValue>& out) {
    const core::Json written = StyleWriter::write(block);
    for (const auto& [key, value] : written.items()) {
        StyleValue& entry = out.emplace_back(origin);
        entry.key = key;
        entry.value = value;
    }
}

// The last value of a key of a part applies, since every layer and block applies over those before it.
void GuiInspector::markApplied(std::vector<StyleValue>& values) {
    for (std::size_t index = values.size(); index-- > 0;) {
        StyleValue& value = values[index];
        const auto later = std::ranges::find_if(values.begin() + static_cast<std::ptrdiff_t>(index) + 1, values.end(), [&](const StyleValue& other) { return other.part == value.part && other.key == value.key; });
        value.applied = later == values.end();
    }
}

void GuiInspector::collectFocusPath(const Gui& gui, std::vector<const Component*>& out) {
    out.clear();
    if (!collectFocusPathFrom(gui.getRoot(), out)) {
        out.clear();
    }
}

// The path runs through the nodes that hold the focus within them down to the node that holds it.
bool GuiInspector::collectFocusPathFrom(const Component& node, std::vector<const Component*>& out) {
    out.push_back(&node);
    if (node.getInteraction().has(InteractionState::State::Focused)) {
        return true;
    }

    for (const auto& child : node.getChildren()) {
        if (collectFocusPathFrom(*child, out)) {
            return true;
        }
    }

    out.pop_back();
    return false;
}

void GuiInspector::setInspecting(bool value) {
    inspecting = value;
    if (!inspecting) {
        events.clear();
    }
}

void GuiInspector::beginFrame() {
    ++frame;
    recorded.swap(recording);
    recording.clear();
}

void GuiInspector::noteDrawn(Context& context, const Component& node, const math::Rect2D& bounds) {
    const Context::Reshape shape = context.getReshape();
    const math::Insets margin = node.getMargin(context.isRightToLeft());
    const std::optional<math::Rect2D> clip = context.getClip();
    recording.push_back({
        .node = &node,
        .frame = context.getFrame(),
        .clip = clip,
        .margin = shape.apply(outset(bounds, margin)),
        .border = shape.apply(bounds),
        .content = shape.apply(bounds.inset(node.getContentPadding(context))),
        .screenClip = clip ? std::optional(shape.apply(*clip)) : std::nullopt,
    });
}

bool GuiInspector::isBefore(const Drawn* first, const Drawn* second) noexcept {
    return first->node == second->node ? first->frame < second->frame : std::less<>()(first->node, second->node);
}

// A node of the record is the node that drew there only while it last drew in that frame, so a node made since then at the place of one that left finds nothing.
const GuiInspector::Drawn* GuiInspector::findDrawn(std::span<const Drawn* const> records, const Component& node) noexcept {
    Drawn wanted;
    wanted.node = &node;
    wanted.frame = node.getDrawnFrame();

    const auto found = std::ranges::lower_bound(records, &wanted, isBefore);
    if (found == records.end() || (*found)->node != &node || (*found)->frame != wanted.frame) {
        return nullptr;
    }

    return *found;
}

// The bands of the margin and of the padding shade between the boxes, the border box outlines, and a clip that cuts the node outlines where it cuts. The bounds lie on the screen already, so they draw without the transforms of the nodes around the GUI.
void GuiInspector::drawLayoutBounds(Context& context, std::size_t first) const {
    if (!layoutBoundsVisible) {
        return;
    }

    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    for (std::size_t index = first; index < recording.size(); ++index) {
        const Drawn& drawn = recording[index];
        for (const auto& [outer, inner, color] : {std::tuple{drawn.margin, drawn.border, kMarginColor}, std::tuple{drawn.border, drawn.content, kPaddingColor}}) {
            painter.drawShape({.bounds = math::Rect2D::fromMinMax(outer.getMin(), {outer.getRight(), inner.y}), .color = color});
            painter.drawShape({.bounds = math::Rect2D::fromMinMax({outer.x, inner.getBottom()}, outer.getMax()), .color = color});
            painter.drawShape({.bounds = math::Rect2D::fromMinMax({outer.x, inner.y}, {inner.x, inner.getBottom()}), .color = color});
            painter.drawShape({.bounds = math::Rect2D::fromMinMax({inner.getRight(), inner.y}, {outer.getRight(), inner.getBottom()}), .color = color});
        }

        painter.drawOutline(drawn.border, 0.0F, kBorderWidth, kBorderColor);
        if (drawn.screenClip && !drawn.screenClip->contains(drawn.border)) {
            painter.drawOutline(*drawn.screenClip, 0.0F, kClipWidth, kClipColor);
        }
    }

    if (!list.empty()) {
        context.getBackend().addSegment({.list = &list});
    }
}

// An event keeps its fields as the type registry describes them, so the log outlives the queue that held the event.
void GuiInspector::logEvent(std::string_view kind, const NodeEvent& event) {
    if (!inspecting) {
        return;
    }

    if (events.size() == kEventLimit) {
        events.pop_front();
    }

    Event& entry = events.emplace_back();
    entry.frame = frame;
    entry.kind = kind;
    entry.node = event.getId();
    entry.name = event.getName();
    entry.value = core::Json::object();
    const core::TypeDescriptor& type = event.getType();
    for (const core::TypeDescriptor::Property& property : type.getProperties()) {
        entry.value[property.getName()] = core::VariantJson::toJson(type.read(event.getValue(), property));
    }

    if (const KindEvent* told = event.as<KindEvent>()) {
        told->forEachField([&entry](const std::string& name, const core::Variant& value) { entry.value[name] = core::VariantJson::toJson(value); });
    }

    if (const NodeEvent::Cell* cell = event.getCell()) {
        entry.item = cell->item;
        entry.index = cell->index;
    }
}

math::Rect2D GuiInspector::outset(const math::Rect2D& rect, const math::Insets& insets) noexcept {
    return {rect.x - insets.left, rect.y - insets.top, rect.width + insets.getHorizontal(), rect.height + insets.getVertical()};
}

} // namespace haylen::ui
