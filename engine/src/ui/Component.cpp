#include "haylen/ui/Component.hpp"

#include <algorithm>
#include <array>
#include <cmath>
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
#include "ui/Typography.hpp"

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
    measuredFrame = 0;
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
    measuredFrame = 0;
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

    if (invalidation.isEmpty() && changedNodes != nullptr) {
        changedNodes->push_back(handle);
    }

    invalidation |= what;
}

// The states that the node and its parts gathered while it drew replace those of the last frame, and a difference marks the paint, and the style too, since a style may look different in each state.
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
        interaction = pendingInteraction;
        invalidate(Invalidation::kPaint | Invalidation::kStyle);
    }

    pendingInteraction.clear();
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

math::Vec2 Component::measure(Context& context, float availableWidth) {
    if (!common.visible || isFloating()) {
        return {};
    }

    // Parents measure a child before drawing it and the child is measured again while it draws, so one answer per frame and width is kept.
    if (measuredFrame == context.getFrame() && measuredWidth == availableWidth) {
        return measuredSize;
    }

    const math::Insets& margin = common.margin;
    const float inner = std::max(0.0F, availableWidth - margin.getHorizontal());
    const float offered = common.width.value_or(getBoundedWidth(inner));
    const bool writing = pushWriting(context);
    const bool styled = pushStyle(context, false);
    const math::Vec2 content = measureContent(context, offered);

    if (styled) {
        context.popStyle();
    }

    if (writing) {
        context.popWriting();
    }

    math::Vec2 size{common.width.value_or(getBoundedWidth(content.x)), common.height.value_or(getBoundedHeight(content.y))};

    // A node with an aspect ratio takes its height from its width, its width from a fixed height, or the whole width it is offered when neither is fixed.
    if (common.aspectRatio) {
        const float ratio = *common.aspectRatio;
        if (common.height && !common.width) {
            size.x = getBoundedWidth(*common.height * ratio);
        } else {
            size.x = common.width.value_or(inner < CommonProperties::kUnbounded ? getBoundedWidth(inner) : size.x);
            size.y = getBoundedHeight(size.x / ratio);
        }
    }

    measuredSize = {size.x + margin.getHorizontal(), size.y + margin.getVertical()};
    measuredFrame = context.getFrame();
    measuredWidth = availableWidth;
    return measuredSize;
}

void Component::draw(Context& context, const math::Rect& layout) {
    if (!common.visible) {
        return;
    }

    math::Rect bounds = layout.inset(common.margin).translated(transform->offset);
    if (common.aspectRatio) {
        bounds = fitAspect(bounds, *common.aspectRatio);
    }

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

    Component* outer = context.getDrawingNode();
    const std::size_t firstTarget = focus.getTargetCount();
    context.setDrawingNode(this);
    renderReshaped(context, bounds);
    drawDetachedChildren(context, bounds);
    context.setDrawingNode(outer);
    commitInteraction(context, firstTarget);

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

// The context carries the transform to the draws of the node that go around the ImGui vertices, such as rich text. The vertices the node draws in its window and in the child windows it begins, such as scroll areas, take the transform once it drew them, while popups, tooltips and the other windows of their own keep their look.
void Component::renderReshaped(Context& context, const math::Rect& bounds) {
    if (!transform->isReshaping()) {
        render(context, bounds);
        return;
    }

    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const int firstVertex = window->DrawList->VtxBuffer.Size;
    const int firstWindow = GImGui->WindowsActiveCount;
    context.pushReshape(*transform, bounds.getCenter());
    render(context, bounds);
    context.popReshape();

    reshapeSince(firstVertex, firstWindow, *transform, bounds.getCenter());
}

void Component::reshapeSince(int firstVertex, int firstWindow, const Transform& shape, math::Vec2 center) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    reshape(*window->DrawList, firstVertex, shape, center, false);
    for (ImGuiWindow* child : GImGui->Windows) {
        const bool beganInside = child != window && child->RootWindow == window->RootWindow && child->BeginOrderWithinContext >= firstWindow;
        if (beganInside && child->LastFrameActive == GImGui->FrameCount) {
            reshape(*child->DrawList, 0, shape, center, true);
        }
    }
}

math::Rect Component::getAnchoredBounds(Context& context, const math::Rect& parent) {
    const Backend& backend = context.getBackend();
    math::Rect area = parent;
    if (common.anchorArea == Anchor::Area::Safe) {
        area = backend.getLiftedSafeRect();
    } else if (common.anchorArea == Anchor::Area::Screen) {
        area = backend.getLiftedDisplayRect();
    }

    return common.anchor.value_or(Anchor{}).place(measure(context, area.width), area);
}

void Component::reshape(ImDrawList& list, int firstVertex, const Transform& shape, math::Vec2 center, bool clips) {
    const std::array<std::pair<unsigned, float>, 4> channels{{
        {IM_COL32_R_SHIFT, shape.tint.r},
        {IM_COL32_G_SHIFT, shape.tint.g},
        {IM_COL32_B_SHIFT, shape.tint.b},
        {IM_COL32_A_SHIFT, shape.tint.a * shape.opacity},
    }};

    for (int index = firstVertex; index < list.VtxBuffer.Size; ++index) {
        ImDrawVert& vertex = list.VtxBuffer[index];
        vertex.pos = {center.x + (vertex.pos.x - center.x) * shape.scale.x, center.y + (vertex.pos.y - center.y) * shape.scale.y};

        ImU32 color = 0;
        for (const auto& [shift, factor] : channels) {
            const float value = static_cast<float>((vertex.col >> shift) & 0xFFU) * std::clamp(factor, 0.0F, 1.0F);
            color |= static_cast<ImU32>(std::lround(value)) << shift;
        }

        vertex.col = color;
    }

    if (!clips) {
        return;
    }

    for (ImDrawCmd& command : list.CmdBuffer) {
        const ImVec2 first{center.x + (command.ClipRect.x - center.x) * shape.scale.x, center.y + (command.ClipRect.y - center.y) * shape.scale.y};
        const ImVec2 second{center.x + (command.ClipRect.z - center.x) * shape.scale.x, center.y + (command.ClipRect.w - center.y) * shape.scale.y};
        command.ClipRect = {std::min(first.x, second.x), std::min(first.y, second.y), std::max(first.x, second.x), std::max(first.y, second.y)};
    }
}

// Children outside the layout draw after it: anchored ones where their anchor places them, and floating ones over everything, from their own position.
void Component::drawDetachedChildren(Context& context, const math::Rect& bounds) {
    for (const auto& child : children) {
        if (!child->common.visible) {
            continue;
        }

        if (child->common.anchor) {
            child->draw(context, child->getAnchoredBounds(context, bounds));
        } else if (child->isFloating()) {
            child->draw(context, {bounds.x, bounds.y, 0.0F, 0.0F});
        }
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
        Surfaces::drawShadow(context, frame, context.getMetric(Theme::Metric::ControlRadius));
        Surfaces::draw(context, Theme::Surface::Tooltip, frame, context.getColor(Theme::Color::Tooltip));

        const std::string_view text = context.getText(common.tooltip);
        const math::Vec2 measured = Typography::measureParagraph(context, Theme::Font::Caption, text, context.getMetric(Theme::Metric::TooltipWidth));
        const ImVec2 cursor = ImGui::GetCursorScreenPos();
        Typography::drawParagraph(context, Theme::Font::Caption, {cursor.x, cursor.y, measured.x, measured.y}, context.getColor(Theme::Color::OnTooltip), text, Alignment::Start);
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
    return child->common.visible && !child->common.anchor && !child->isFloating();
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
