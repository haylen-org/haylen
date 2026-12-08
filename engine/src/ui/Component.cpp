#include "haylen/ui/Component.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>

#include <imgui.h>
#include <imgui_internal.h>

#include "haylen/input/Controls.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ImGuiConverter.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

float Component::align(Alignment alignment, float start, float available, float size) noexcept {
    switch (alignment) {
    case Alignment::Center:
        return start + (available - size) * 0.5F;
    case Alignment::End:
        return start + available - size;
    default:
        return start;
    }
}

std::optional<Component::Notice> Component::noticeFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kNoticeNames, name);
    if (found == kNoticeNames.end()) {
        return std::nullopt;
    }

    return static_cast<Notice>(found - kNoticeNames.begin());
}

void Component::setListening(Notice notice, bool value) noexcept {
    listening = value ? listening | toBit(notice) : listening & static_cast<std::uint16_t>(~toBit(notice));
}

void Component::describe(KindBuilder<Component>& builder) {
    using Common = CommonProperties;
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    const core::TypeDescriptor::Flags animated{.animate = true, .inspect = true};
    builder.name("Component");
    builder.property<&Component::common, &Common::visible>("visible", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility, .flags = inspected});
    builder.property<&Component::common, &Common::enabled>("enabled", {.invalidation = Invalidation::kStyle | Invalidation::kAccessibility, .flags = inspected});
    builder.property<&Component::common, &Common::tooltip>("tooltip", {.invalidation = Invalidation::kPaint});
    builder.property<&Component::common, &Common::grow>("grow", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = 1000.0, .flags = animated});
    builder.length<&Component::common, &Common::width>("width", {.invalidation = Invalidation::kLayout, .flags = {.inspect = true}});
    builder.length<&Component::common, &Common::height>("height", {.invalidation = Invalidation::kLayout, .flags = {.inspect = true}});
    builder.property<&Component::common, &Common::aspectRatio>("aspectRatio", {.invalidation = Invalidation::kLayout, .minimum = kMinAspectRatio, .maximum = kMaxAspectRatio, .flags = {.inspect = true}});
    builder.property<&Component::common, &Common::minWidth>("minWidth", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .flags = animated});
    builder.property<&Component::common, &Common::maxWidth>("maxWidth", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .flags = animated});
    builder.property<&Component::common, &Common::minHeight>("minHeight", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .flags = animated});
    builder.property<&Component::common, &Common::maxHeight>("maxHeight", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .flags = animated});
    builder.choice<kAlignments, &Component::common, &Common::align>("align", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.custom<&Component::readAnchor, &Component::writeAnchor>("anchor", {.invalidation = Invalidation::kLayout});
    builder.choice<kAnchorAreas, &Component::common, &Common::anchorArea>("anchorTo", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.property<&Component::common, &Common::margin>("margin", {.invalidation = Invalidation::kLayout});
    builder.choice<kPositions, &Component::common, &Common::position>("position", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.custom<&Component::readInset, &Component::writeInset>("inset", {.invalidation = Invalidation::kLayout});
    builder.property<&Component::common, &Common::zIndex>("zIndex", {.invalidation = Invalidation::kPaint, .minimum = kMinZIndex, .maximum = kMaxZIndex, .flags = inspected});
    builder.choice<kOverflows, &Component::common, &Common::overflow>("overflow", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.choice<kDirections, &Component::common, &Common::direction>("direction", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.property<&Component::common, &Common::language>("language", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.property<&Component::common, &Common::theme>("theme", {.invalidation = Invalidation::kStyle, .flags = inspected});
    builder.custom<&Component::readStyle, &Component::writeStyle>("style", {.invalidation = Invalidation::kStyle});
    builder.choice<platform::Window::kCursorNames, &Component::common, &Common::cursor>("cursor", {.flags = inspected});
    builder.property<&Component::common, &Common::focusable>("focusable", {.invalidation = Invalidation::kAccessibility, .flags = inspected});
    builder.property<&Component::common, &Common::autofocus>("autofocus", {.flags = inspected});
    builder.property<&Component::common, &Common::focusScope>("focusScope", {.flags = inspected});
    builder.property<&Component::common, &Common::focusRing>("focusRing", {.flags = inspected});
    builder.choice<kFocusWraps, &Component::common, &Common::focusWrap>("focusWrap", {.flags = inspected});
    for (const std::string_view key : kNeighborKeys) {
        builder.custom<&Component::readNeighbor, &Component::writeNeighbor>(std::string(key));
    }

    builder.property<&Component::common, &Common::accessibilityLabel>("accessibilityLabel", {.invalidation = Invalidation::kAccessibility});
    builder.property<&Component::common, &Common::accessibilityHint>("accessibilityHint", {.invalidation = Invalidation::kAccessibility});
    builder.property<&Component::common, &Common::accessibilityHidden>("accessibilityHidden", {.invalidation = Invalidation::kAccessibility, .flags = inspected});
    builder.choice<platform::AccessibilityElement::kRoleNames, &Component::common, &Common::accessibilityRole>("accessibilityRole", {.invalidation = Invalidation::kAccessibility, .flags = inspected});
    builder.event<Mounted>().event<Unmounted>().event<Shown>().event<Hidden>().event<Hovered>().event<Pressed>().event<Released>().event<Dragged>().event<Scrolled>().event<Focused>().event<Blurred>().event<Cancelled>();
}

void Component::readAnchor(PropertyReader& reader, std::string_view name, Invalidation what) {
    std::string anchor;
    reader.read(name, what, anchor);
    if (anchor == "none") {
        common.anchor.reset();
    } else if (!anchor.empty()) {
        common.anchor = Anchor::fromName(anchor);
        if (!common.anchor) {
            reader.fail(name, "must be \"none\" or an anchor name such as \"topLeft\", \"center\" or \"stretchHorizontal\"");
        }
    }
}

core::Json Component::writeAnchor(std::string_view) const {
    return common.anchor ? core::Json(common.anchor->getName()) : core::Json("none");
}

// An inset may reach past the side of its container, so its sides take negative distances too.
void Component::readInset(PropertyReader& reader, std::string_view name, Invalidation what) {
    reader.read(name, what, common.inset, PropertyReader::Sign::Any);
}

core::Json Component::writeInset(std::string_view) const {
    return PropertyWriter::toJson(common.inset);
}

void Component::readStyle(PropertyReader& reader, std::string_view name, Invalidation what) {
    if (const core::Json* style = reader.take(name, what)) {
        common.style = style->is_null() ? nullptr : std::make_shared<const Style>(Style::fromJson(*style, reader.getQualifiedName(name)));
    }
}

core::Json Component::writeStyle(std::string_view) const {
    return common.style != nullptr ? common.style->getDefinition() : core::Json();
}

std::size_t Component::toNeighborIndex(std::string_view key) noexcept {
    return static_cast<std::size_t>(std::ranges::find(kNeighborKeys, key) - kNeighborKeys.begin());
}

void Component::readNeighbor(PropertyReader& reader, std::string_view name, Invalidation what) {
    reader.read(name, what, common.focusNeighbors[toNeighborIndex(name)]);
}

core::Json Component::writeNeighbor(std::string_view name) const {
    const std::string& neighbor = common.focusNeighbors[toNeighborIndex(name)];
    return neighbor.empty() ? core::Json() : core::Json(neighbor);
}

core::Json Component::getProperties() const {
    return kindDescriptor->write(*this);
}

void Component::settleChange(const KindDescriptor::Property& property) {
    const PropertyReader changed(getKind(), property.getName());
    completeProperties(changed);
    invalidate(property.getInvalidation());
}

bool Component::pushStyle(Context& context, bool drawing) const {
    if (common.theme.empty() && !common.style) {
        return false;
    }

    context.pushStyle(common.theme, common.style.get(), drawing);
    return true;
}

// A node that sets its direction or language measures and draws itself and its children in them.
bool Component::pushWriting(Context& context) const {
    if (!common.direction && common.language.empty()) {
        return false;
    }

    context.pushWriting(common.direction, common.language.empty() ? std::nullopt : std::optional<std::string>(common.language));
    return true;
}

Invalidation Component::apply(const core::Json& properties) {
    PropertyReader reader(properties, getKind());
    kindDescriptor->read(reader, *this);
    completeProperties(reader);
    reader.finish();
    layoutCache.invalidate();
    return reader.getInvalidation();
}

void Component::invalidate(Invalidation what) {
    if (what.has(Invalidation::kStyle | Invalidation::kStructure)) {
        what |= Invalidation::kLayout;
    }

    if (what.has(Invalidation::kLayout)) {
        what |= Invalidation::kPaint;
    }

    if (what.isEmpty()) {
        return;
    }

    if (what.has(Invalidation::kPaint)) {
        paintDirty = true;
    }

    if (invalidation.isEmpty() && changedNodes != nullptr) {
        changedNodes->push_back(handle);
    }

    invalidation |= what;

    // A change of a property may change how the node sits in its parent, such as its size or its margin, so the layout starts from the parent.
    if (what.has(Invalidation::kLayout)) {
        markLayout(true);
    }

    // The nodes inside read the theme and the style of the node, so a change of its style forgets their measures too.
    if (what.has(Invalidation::kStyle)) {
        forgetInnerLayouts();
    }
}

void Component::forgetInnerLayouts() {
    for (const std::unique_ptr<Component>& child : children) {
        child->layoutCache.invalidate();
        child->forgetInnerLayouts();
    }
}

void Component::invalidateLayout() {
    markLayout(false);
}

bool Component::isRelayoutBoundary() const noexcept {
    const bool fixedWidth = common.width.has_value() || (common.height.has_value() && common.aspectRatio.has_value());
    const bool fixedHeight = common.height.has_value() || (common.width.has_value() && common.aspectRatio.has_value());
    const bool inGui = relayoutRoots != nullptr;
    return parent == nullptr || (inGui && (isFloating() || (fixedWidth && fixedHeight)));
}

// The walk forgets the measures of every node it passes and stops at the first relayout boundary, which its GUI lays out again in the next frame in the rectangle it had. A node of a collection cell has no GUI, so its walk reaches the root of the cell, which its collection measures and arranges every frame.
void Component::markLayout(bool fromParent) {
    layoutCache.invalidate();
    Component* boundary = this;
    if (fromParent || !isRelayoutBoundary()) {
        for (Component* node = parent; node != nullptr; node = node->parent) {
            node->layoutCache.invalidate();
            boundary = node;
            if (node->isRelayoutBoundary()) {
                break;
            }
        }
    }

    if (boundary->relayoutRoots != nullptr && !boundary->relayoutListed) {
        boundary->relayoutRoots->push_back(boundary->handle);
        boundary->relayoutListed = true;
    }
}

// The states that the node and its parts gathered while it drew replace those of the last frame. A change of the pointer, the presses or the focus records the highlight and the focus ring again, and a change of any other state, such as a check box that the person checked, records the whole paint.
void Component::commitInteraction(Context& context, std::size_t firstTarget) {
    using State = InteractionState::State;
    FocusNavigator& focus = context.getFocus();
    const bool focusWithin = focus.findFocusedSince(firstTarget).has_value();
    const bool focused = focusWithin && isFocusable() && children.empty();
    pendingInteraction.set(State::Disabled, !common.enabled);
    pendingInteraction.set(State::FocusWithin, focusWithin);
    pendingInteraction.set(State::Focused, focused);
    pendingInteraction.set(State::FocusVisible, focused && focus.isRingVisible());

    if (pendingInteraction != interaction) {
        if (isPaintInteractive() || getSteadyState(pendingInteraction) != getSteadyState(interaction)) {
            paintDirty = true;
        }

        interaction = pendingInteraction;
        highlightDirty = true;
    }

    if (pendingPartSignature != partSignature) {
        partSignature = pendingPartSignature;
        highlightDirty = true;
        paintDirty = paintDirty || isPaintInteractive();
    }

    pendingInteraction.clear();
    pendingPartSignature = 0;
}

InteractionState Component::getSteadyState(InteractionState state) noexcept {
    using State = InteractionState::State;
    for (const State moving : {State::Hovered, State::Pressed, State::Focused, State::FocusVisible, State::FocusWithin}) {
        state.set(moving, false);
    }

    return state;
}

void Component::addPartState(ImGuiID item, const InteractionState& state) noexcept {
    using State = InteractionState::State;
    const std::uint64_t pressed = state.has(State::Pressed) ? 2U : 0U;
    const std::uint64_t value = (std::uint64_t{item} << 2U) | pressed | (state.has(State::Hovered) ? 1U : 0U);
    pendingPartSignature = (pendingPartSignature ^ value) * kSignaturePrime;
}

void Component::setFocusRing(const math::Rect& ring, float radius, bool clipped) noexcept {
    pendingFocusRing = FocusRing{.bounds = ring, .radius = radius, .clipped = clipped};
}

DrawList& Component::beginLayer(PaintLayer layer) {
    DrawList& list = paintStore->layers[static_cast<std::size_t>(layer)];
    list.clear();
    return list;
}

// The paint of the node replays where the node draws, moved from the place of its layout to the place it draws in, under its children with the layers that it does not place after them, and then over them.
void Component::playPaint(Context& context, bool beforeChildren) {
    const math::Vec2 offset = drawnBounds.getMin() - layoutBounds.getMin();
    if (beforeChildren) {
        context.playNode(paintStore, paintStore->content, paintStore->layers, DrawListPlayer::Part::BeforeChildren, offset);
        return;
    }

    // A node that records its paint again at the end of this frame may paint over its children only then, and the frame replays the paint it records.
    if (isRepaintDue(context) || paintStore->content.findChildren() < paintStore->content.size()) {
        context.playNode(paintStore, paintStore->content, paintStore->layers, DrawListPlayer::Part::AfterChildren, offset);
    }
}

math::Rect Component::getPaintArea() const noexcept {
    return {layoutBounds.x, layoutBounds.y, drawnBounds.width, drawnBounds.height};
}

bool Component::isRepaintDue(const Context& context) const noexcept {
    return paintDirty || getPaintArea() != paintBounds || context.getPaintRevision() != paintRevision || (paintReadsScale && drawnScale != paintedScale);
}

// The node records its paint at the end of the frame it drew in, once its parts told their states, and only what changed: its paint, its highlight or its focus ring.
void Component::recordPaint(Context& context) {
    const math::Rect area = getPaintArea();
    const bool repainting = isRepaintDue(context);
    if (repainting) {
        paintDirty = false;
        highlightDirty = true;
        paintBounds = area;
        paintRevision = context.getPaintRevision();
        ++paintRecords;
        paintStore->content.clear();
        PaintContext paintContext(context, area, drawnBounds.getMin() - layoutBounds.getMin());
        Painter painter(paintStore->content);
        const Context::PaintScale scale(context, drawnScale);
        paint(paintContext, painter);
        paintedScale = drawnScale;
        paintReadsScale = scale.isRead();
    }

    if (highlightDirty) {
        highlightDirty = false;
        PaintContext paintContext(context, area, drawnBounds.getMin() - layoutBounds.getMin());
        Painter painter(beginLayer(PaintLayer::Highlight));
        paintHighlight(paintContext, painter);
    }

    recordFocusRing(context, repainting);
}

// The ring lies in UI coordinates while the node draws and records in the coordinates of its layout, so a ring that only scrolls with its node records nothing, while a node that records its paint again records its ring too, which follows the theme.
void Component::recordFocusRing(Context& context, bool repainting) {
    std::optional<FocusRing> ring = std::exchange(pendingFocusRing, std::nullopt);
    if (ring) {
        ring->bounds = ring->bounds.translated(layoutBounds.getMin() - drawnBounds.getMin());
    }

    if (ring == focusRing && (!repainting || !ring)) {
        return;
    }

    focusRing = ring;
    Painter painter(beginLayer(PaintLayer::Focus));
    if (focusRing) {
        Widgets::paintFocusRing(painter, context, focusRing->bounds, focusRing->radius, focusRing->clipped);
    }
}

float Component::getBoundedWidth(float width) const noexcept {
    return std::clamp(width, common.minWidth, std::max(common.minWidth, common.maxWidth));
}

float Component::getBoundedHeight(float height) const noexcept {
    return std::clamp(height, common.minHeight, std::max(common.minHeight, common.maxHeight));
}

float Component::clampWidth(float outer) const noexcept {
    const float margin = common.margin.getHorizontal();
    return common.width ? *common.width + margin : getBoundedWidth(outer - margin) + margin;
}

float Component::clampHeight(float outer) const noexcept {
    const float margin = common.margin.getVertical();
    return common.height ? *common.height + margin : getBoundedHeight(outer - margin) + margin;
}

float Component::boundWidth(float outer) const noexcept {
    const float margin = common.margin.getHorizontal();
    return getBoundedWidth(outer - margin) + margin;
}

float Component::boundHeight(float outer) const noexcept {
    const float margin = common.margin.getVertical();
    return getBoundedHeight(outer - margin) + margin;
}

math::Vec2 Component::measure(LayoutContext& layout, const Constraints& constraints) {
    if (!common.visible || isFloating()) {
        baseline.reset();
        return {};
    }

    LayoutStats& stats = layout.getStats();
    if (const LayoutCache::Measure* kept = layoutCache.find(layout, constraints)) {
        ++stats.cacheHits;
        baseline = kept->baseline;
        return kept->size;
    }

    ++stats.measures;
    Context& context = layout.getContext();
    const float marginWidth = common.margin.getHorizontal();
    const float marginHeight = common.margin.getVertical();
    const float availableWidth = constraints.getAvailableWidth();
    const float inner = std::max(0.0F, availableWidth - marginWidth);
    const float offered = common.width.value_or(getBoundedWidth(inner));
    const float availableHeight = constraints.isHeightBounded() ? std::max(0.0F, constraints.getAvailableHeight() - marginHeight) : Constraints::kUnbounded;
    const Constraints content = constraints.isHeightBounded() ? Constraints::atMost({offered, common.height.value_or(getBoundedHeight(availableHeight))}) : Constraints::forWidth(offered);
    const bool writing = pushWriting(context);
    const bool styled = pushStyle(context, false);
    pendingBaseline.reset();
    const math::Vec2 measured = measureContent(layout, content);

    if (styled) {
        context.popStyle();
    }

    if (writing) {
        context.popWriting();
    }

    // What the content measures rounds up to whole pixels, so the edges that the arrange rounds never cut a pixel of it, such as the end of a line of text that then would wrap or shrink, while the width it was offered still bounds it.
    const math::Vec2 whole{std::min(layout.ceilX(measured.x), std::max(measured.x, offered)), layout.ceilY(measured.y)};
    math::Vec2 size{common.width.value_or(getBoundedWidth(whole.x)), common.height.value_or(getBoundedHeight(whole.y))};

    // A node with an aspect ratio takes its height from its width, its width from a fixed height, or the whole width it is offered when neither is fixed.
    if (common.aspectRatio) {
        const float ratio = *common.aspectRatio;
        if (common.height && !common.width) {
            size.x = getBoundedWidth(*common.height * ratio);
        } else {
            size.x = common.width.value_or(inner < Constraints::kUnbounded ? getBoundedWidth(inner) : size.x);
            size.y = getBoundedHeight(size.x / ratio);
        }
    }

    // A parent that gives the node an exact size gets that size whatever the content asks for.
    if (constraints.getWidthMode() == Constraints::Mode::Exactly) {
        size.x = std::max(0.0F, constraints.getAvailableWidth() - marginWidth);
    }

    if (constraints.getHeightMode() == Constraints::Mode::Exactly) {
        size.y = std::max(0.0F, constraints.getAvailableHeight() - marginHeight);
    }

    const math::Vec2 outer{size.x + marginWidth, size.y + marginHeight};
    baseline = pendingBaseline ? std::optional<float>(common.margin.getTop().value_or(0.0F) + *pendingBaseline) : std::nullopt;
    layoutCache.store(layout, constraints, outer, baseline);
    return outer;
}

// The edges of the bounds land on the pixels of the screen, so neighbors that share an edge never leave a gap between them, and the bounds keep the aspect ratio of the node.
void Component::arrange(LayoutContext& layout, const math::Rect& rect) {
    if (!common.visible) {
        return;
    }

    if (!layout.isForced() && !layoutCache.needsArrange() && layoutCache.getArranged() == rect) {
        return;
    }

    ++layout.getStats().arranges;
    Context& context = layout.getContext();
    math::Rect bounds = rect.inset(common.margin.resolve(context.isRightToLeft()));
    if (common.aspectRatio) {
        bounds = fitAspect(bounds, *common.aspectRatio);
    }

    layoutBounds = layout.roundEdges(bounds);
    layoutCache.setArranged(rect);

    const bool writing = pushWriting(context);
    const bool styled = pushStyle(context, false);
    arrangeContent(layout, layoutBounds);
    arrangeDetachedChildren(layout, layoutBounds);

    if (styled) {
        context.popStyle();
    }

    if (writing) {
        context.popWriting();
    }
}

// Children outside the flow lie over their parent: anchored ones where their anchor places them, floating ones from the position of the parent, and absolute ones at their inset from its sides.
void Component::arrangeDetachedChildren(LayoutContext& layout, const math::Rect& bounds) {
    for (const auto& child : children) {
        if (!child->common.visible) {
            continue;
        }

        if (child->common.anchor) {
            child->arrange(layout, child->getAnchoredBounds(layout, bounds));
        } else if (child->isFloating()) {
            child->arrange(layout, {bounds.x, bounds.y, 0.0F, 0.0F});
        } else if (child->common.position == Position::Absolute) {
            child->arrange(layout, child->getAbsoluteBounds(layout, bounds));
        }
    }
}

// A node with both sides of an axis set stretches between them unless it has a size of its own, and a node with neither side set sits at the start of the area, where start follows the direction of the container.
math::Rect Component::getAbsoluteBounds(LayoutContext& layout, const math::Rect& area) {
    const bool rightToLeft = layout.getContext().isRightToLeft();
    const DirectionalInsets::Sides sides = common.inset.resolveSides(rightToLeft);
    const float room = std::max(0.0F, area.width - sides.left.value_or(0.0F) - sides.right.value_or(0.0F));
    const float tall = std::max(0.0F, area.height - sides.top.value_or(0.0F) - sides.bottom.value_or(0.0F));
    const math::Vec2 size = measure(layout, Constraints::forWidth(room));
    const float width = sides.left && sides.right && !common.width ? boundWidth(room) : size.x;
    const float height = sides.top && sides.bottom && !common.height ? boundHeight(tall) : size.y;

    float x = rightToLeft ? area.getRight() - width : area.x;
    if (sides.left) {
        x = area.x + *sides.left;
    } else if (sides.right) {
        x = area.getRight() - *sides.right - width;
    }

    float y = area.y;
    if (sides.top) {
        y = area.y + *sides.top;
    } else if (sides.bottom) {
        y = area.getBottom() - *sides.bottom - height;
    }

    return {x, y, width, height};
}

void Component::draw(Context& context) {
    if (!common.visible) {
        return;
    }

    const math::Rect bounds = layoutBounds.translated(context.getTranslation() + transform->offset);
    const bool appeared = drawnFrame == 0 || drawnFrame + 1 != context.getFrame();
    drawnBounds = bounds;
    drawnFrame = context.getFrame();

    ImGui::PushID(static_cast<int>(key.getValue()));
    drawId = ImGui::GetID("##node");
    FocusNavigator& focus = context.getFocus();
    focus.enter(*this, drawId, bounds);
    AccessibilityTree& accessibility = context.getAccessibility();
    if (accessibility.isEnabled()) {
        accessibility.enter(context, *this, drawId, bounds);
    }

    while (const std::optional<FocusNavigator::Notice> notice = focus.takeNotice(drawId)) {
        reportFocus(context, *notice);
    }

    if (appeared && isListening(Notice::Show)) {
        context.emit(*this, Shown{});
    }

    // Autofocus takes the focus when the node appears and the focus is elsewhere, such as when its GUI mounts or its dialog opens. A focus that the GUI asked for holds only while the person presses nothing after it, since a press chose a control of its own.
    if (common.autofocus && appeared && isFocusable() && !focus.hasFocusHere()) {
        requestFocus(context);
    }

    if (focusRequested && focusRequestPresses != context.getBackend().getPressCount()) {
        focusRequested = false;
    }

    const bool styled = pushStyle(context, true);

    if (focus.takeArrival(drawId)) {
        context.playSound(Theme::Sound::Focus);
    }

    if (!common.enabled) {
        ImGui::BeginDisabled();
    }

    const bool writing = pushWriting(context);

    if (common.cursor && isPointerOver(bounds)) {
        context.getBackend().setCursor(*common.cursor);
    }

    // A raised node takes the pointer over its bounds from the nodes it lies on, as it draws over them.
    const bool raised = isRaised();
    if (raised) {
        context.beginPointerLayer(this);
        context.takePointer(bounds);
    }

    const bool clips = common.overflow == Overflow::Clip;
    if (clips) {
        context.pushClip(bounds);
    }

    Component* outer = context.getDrawingNode();
    const std::size_t firstTarget = focus.getTargetCount();
    context.setDrawingNode(this);
    context.pushTranslation(transform->offset);
    renderPainted(context, bounds);
    drawInOrder(context, true);
    context.popTranslation();
    context.setDrawingNode(outer);

    if (clips) {
        Context::popClip();
    }

    if (raised) {
        context.endPointerLayer();
    }

    commitInteraction(context, firstTarget);
    recordPaint(context);

    // A node that is disabled, itself or through a node around it, reports nothing of the pointer.
    if (isListeningToPointer() && (ImGui::GetCurrentContext()->CurrentItemFlags & ImGuiItemFlags_Disabled) == 0) {
        reportPointer(context, bounds);
    }

    if (!common.enabled) {
        ImGui::EndDisabled();
    }

    drawTooltip(context, bounds);

    if (writing) {
        context.popWriting();
    }

    if (styled) {
        context.popStyle();
    }

    if (accessibility.isEnabled()) {
        accessibility.leave(focus);
    }

    focus.leave();
    ImGui::PopID();
}

// The paint of the node replays around its items and its children, with the transform of the node, which the nodes inside it and the child windows it begins, such as scroll areas, take too, while popups, tooltips and the other windows of their own keep their look.
void Component::renderPainted(Context& context, const math::Rect& bounds) {
    const bool reshaping = transform->isReshaping();
    if (reshaping) {
        context.pushReshape(*transform, bounds.getCenter());
    }

    const math::Vec2 scale = context.getReshape().scale;
    drawnScale = {std::fabs(scale.x), std::fabs(scale.y)};
    const bool ownPaint = playsOwnPaint();
    if (!ownPaint) {
        playPaint(context, true);
    }

    render(context, bounds);

    if (!ownPaint) {
        playPaint(context, false);
    }

    if (reshaping) {
        context.popReshape();
    }
}

math::Rect Component::getAnchoredBounds(LayoutContext& layout, const math::Rect& container) {
    const Backend& backend = layout.getContext().getBackend();
    math::Rect area = container;
    if (common.anchorArea == Anchor::Area::Safe) {
        area = backend.getLiftedSafeRect();
    } else if (common.anchorArea == Anchor::Area::Screen) {
        area = backend.getLiftedDisplayRect();
    }

    return common.anchor.value_or(Anchor{}).place(measure(layout, Constraints::forWidth(area.width)), area);
}

void Component::drawChildren(Context& context) {
    drawInOrder(context, false);
}

// The children draw by ascending z-index without sorting, one pass for each z-index they use, and siblings of one z-index keep their order, so a later sibling draws over an earlier one.
void Component::drawInOrder(Context& context, bool detached) {
    std::optional<int> lowest;
    std::optional<int> highest;
    for (const auto& child : children) {
        if (!child->common.visible || child->isDetached() != detached) {
            continue;
        }

        const int order = child->common.zIndex;
        lowest = std::min(lowest.value_or(order), order);
        highest = std::max(highest.value_or(order), order);
    }

    std::optional<int> current = lowest;
    while (current) {
        std::optional<int> following;
        for (const auto& child : children) {
            if (!child->common.visible || child->isDetached() != detached) {
                continue;
            }

            const int order = child->common.zIndex;
            if (order == *current) {
                child->draw(context);
            } else if (order > *current && order <= *highest) {
                following = std::min(following.value_or(order), order);
            }
        }

        current = following;
    }
}

std::optional<FocusDirection> Component::takeFocusDirection(Context& context) const {
    return context.getFocus().takeDirection(drawId);
}

// The pointer is over a node inside the visible clip of the window being drawn, while no window above it takes the pointer.
bool Component::isPointerOver(const math::Rect& bounds) {
    return ImGui::IsMouseHoveringRect(ImGuiConverter::toImVec2(bounds.getMin()), ImGuiConverter::toImVec2(bounds.getMax())) && ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
}

// Every listening node under the pointer reports it, in the visible part of the node and while no window above takes the pointer.
void Component::reportPointer(Context& context, const math::Rect& bounds) {
    const bool over = isPointerOver(bounds);
    if (over != hovered) {
        hovered = over;

        if (isListening(Notice::Hover)) {
            context.emit(*this, Hovered{.hovered = over});
        }
    }

    if (!reportsPresses()) {
        reportPress(context, over);
    }

    const math::Vec2 distance = context.getWheelDistance();
    if (over && isListening(Notice::Scroll) && !distance.isZero()) {
        context.emit(*this, Scrolled{.deltaX = distance.x, .deltaY = distance.y});
    }
}

// A press that starts over the node follows its button wherever the pointer goes, until the button lets go.
void Component::reportPress(Context& context, bool over) {
    const ImGuiIO& io = ImGui::GetIO();
    const math::Vec2 point = context.toDesign(math::Vec2{io.MousePos.x, io.MousePos.y});
    if (!pressedButton) {
        for (int button = 0; button < static_cast<int>(input::Controls::kMouseButtonCount); ++button) {
            if (!over || !ImGui::IsMouseClicked(button)) {
                continue;
            }

            pressedButton = button;

            if (isListening(Notice::Press)) {
                context.emit(*this, Pressed{.x = point.x, .y = point.y, .button = std::string(getButtonName(button))});
            }

            break;
        }

        return;
    }

    const int button = *pressedButton;
    if (ImGui::IsMouseDown(button)) {
        if (isListening(Notice::Drag) && (io.MouseDelta.x != 0.0F || io.MouseDelta.y != 0.0F)) {
            context.emit(*this, Dragged{.x = point.x, .y = point.y, .deltaX = io.MouseDelta.x, .deltaY = io.MouseDelta.y, .button = std::string(getButtonName(button))});
        }

        return;
    }

    pressedButton.reset();

    if (isListening(Notice::Release)) {
        context.emit(*this, Released{.x = point.x, .y = point.y, .button = std::string(getButtonName(button)), .inside = over});
    }
}

std::string_view Component::getButtonName(int button) {
    return input::Controls::mouseButtonName(static_cast<input::MouseButton>(button));
}

void Component::reportFocus(Context& context, FocusNavigator::Notice notice) {
    switch (notice) {
    case FocusNavigator::Notice::Focus:
        context.emit(*this, Focused{});
        break;
    case FocusNavigator::Notice::Blur:
        context.emit(*this, Blurred{});
        break;
    case FocusNavigator::Notice::Cancel:
        context.emit(*this, Cancelled{});
        break;
    }
}

void Component::drawTooltip(Context& context, const math::Rect& bounds) {
    if (common.tooltip.isEmpty() || !isPointerOver(bounds)) {
        hoverStarted = -1.0;
        return;
    }

    if (hoverStarted < 0.0) {
        hoverStarted = context.getTime();
    }

    // The delay counts the time of the frames, which keep coming until the tooltip shows.
    if (context.getTime() - hoverStarted < context.getMetric(Theme::Metric::TooltipDelay)) {
        context.requestFrame();
        return;
    }

    // The tooltip window takes the size of the text, and the theme paints the tooltip surface behind it, keeping the text inside the padding of a surface image.
    const math::Insets padding = Surfaces::getPadding(context, Theme::Surface::Tooltip);
    const ImVec2 spacing = ImGui::GetStyle().WindowPadding;
    const ImVec2 windowPadding{spacing.x + std::max(padding.left, padding.right), spacing.y + std::max(padding.top, padding.bottom)};
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0.0F, 0.0F, 0.0F, 0.0F));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0.0F);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, windowPadding);

    if (ImGui::BeginTooltip()) {
        context.pushPlainReshape();

        const ImVec2 position = ImGui::GetWindowPos();
        const ImVec2 size = ImGui::GetWindowSize();
        const math::Rect frame{position.x, position.y, size.x, size.y};
        DrawList& list = context.getFrameDrawList();
        Painter painter(list);
        Surfaces::drawShadow(painter, context, frame, context.getMetric(Theme::Metric::ControlRadius));
        Surfaces::draw(painter, context, Theme::Surface::Tooltip, frame, context.getColor(Theme::Color::Tooltip));

        const std::string_view text = context.getText(common.tooltip);
        const math::Vec2 measured = Typography::measureParagraph(context, Theme::Font::Caption, text, context.getMetric(Theme::Metric::TooltipWidth));
        const ImVec2 cursor = ImGui::GetCursorScreenPos();
        Typography::drawParagraph(painter, context, Theme::Font::Caption, {cursor.x, cursor.y, measured.x, measured.y}, context.getColor(Theme::Color::OnTooltip), text, Alignment::Start);
        context.play(list);
        ImGui::Dummy(ImGuiConverter::toImVec2(measured));

        context.popReshape();
        ImGui::EndTooltip();
    }

    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
}

void Component::command(Context& context, std::string_view name, const core::Json& arguments) {
    if (name != "focus" || !isFocusable()) {
        throw std::invalid_argument("The component kind \"" + std::string(getKind()) + "\" does not answer the command \"" + std::string(name) + "\".");
    }

    if (!arguments.is_null() && !(arguments.is_object() && arguments.empty())) {
        throw std::invalid_argument("The \"focus\" command takes no arguments.");
    }

    requestFocus(context);
}

void Component::requestFocus(Context& context) {
    focusRequested = true;
    focusRequestPresses = context.getBackend().getPressCount();
}

// A node that stops drawing lets go of the pointer, so a hover or a press never stays on while it is hidden.
void Component::noticeStoppedDrawing(Context& context) {
    if (drawnFrame != 0 && drawnFrame + 1 == context.getFrame()) {
        drawingStopped(context);

        // A node that no longer draws is neither under the pointer, pressed nor focused.
        if (!interaction.isEmpty()) {
            interaction.clear();
            invalidate(Invalidation::kPaint | Invalidation::kStyle);
        }

        if (std::exchange(hovered, false) && isListening(Notice::Hover)) {
            context.emit(*this, Hovered{.hovered = false});
        }

        if (const std::optional<int> button = std::exchange(pressedButton, std::nullopt); button && isListening(Notice::Release)) {
            const math::Vec2 point = context.toDesign(math::Vec2{ImGui::GetIO().MousePos.x, ImGui::GetIO().MousePos.y});
            context.emit(*this, Released{.x = point.x, .y = point.y, .button = std::string(getButtonName(*button)), .inside = false});
        }

        if (isListening(Notice::Hide)) {
            context.emit(*this, Hidden{});
        }
    }

    for (const auto& child : children) {
        child->noticeStoppedDrawing(context);
    }
}

bool Component::isPlaced(const std::unique_ptr<Component>& child) noexcept {
    return child->common.visible && !child->isDetached();
}

Component* Component::toPointer(const std::unique_ptr<Component>& child) noexcept {
    return child.get();
}

// A rectangle of another shape keeps the ratio by shrinking along its longer side around its center.
math::Rect Component::fitAspect(const math::Rect& area, float ratio) noexcept {
    if (area.height <= 0.0F || area.width / area.height > ratio) {
        const float width = area.height * ratio;
        return {std::floor(area.x + (area.width - width) * 0.5F), area.y, width, area.height};
    }

    const float height = area.width / ratio;
    return {area.x, std::floor(area.y + (area.height - height) * 0.5F), area.width, height};
}

} // namespace haylen::ui
