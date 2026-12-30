#include "haylen/ui/native/NativeView.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/VariantJson.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/DisplayList.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/input/KeyEvent.hpp"
#include "haylen/ui/input/TextEvent.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/style/ResolvedStyle.hpp"
#include "ui/ContractInput.hpp"
#include "ui/Widgets.hpp"
#include "ui/native/NativeViewCompositor.hpp"
#include "ui/native/PlatformView.hpp"

namespace haylen::ui {

void NativeView::describe(KindBuilder<NativeView>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("NativeView");
    builder.property<&NativeView::plugin>("plugin", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.property<&NativeView::view>("view", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.custom<&NativeView::readParams, &NativeView::writeParams>("params", {.invalidation = Invalidation::kPaint});
    builder.choice<&NativeView::mode>("mode", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.choice<&NativeView::viewInteraction>("interaction", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.property<&NativeView::exclusive>("exclusive", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.choice<&NativeView::fit>("fit", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.event<Ready>();
    builder.event<Failed>();
    builder.event<Event>();
}

Component::CommonProperties NativeView::makeDefaults() {
    CommonProperties defaults;
    defaults.focusable = false;
    return defaults;
}

std::optional<std::uint64_t> NativeView::getViewId() const noexcept {
    return platformView != nullptr ? std::optional<std::uint64_t>(platformView->getId()) : std::nullopt;
}

// The view takes the pointer that lands on the node, unless it takes none and leaves it to the GUI under it.
PointerCoverage NativeView::getPointerCoverage() const noexcept {
    if (isShowingView() && viewInteraction != platform::NativeViewsClient::Interaction::None) {
        return PointerCoverage::Take;
    }

    return Component::getPointerCoverage();
}

// A picture of a view takes the pointer as its interaction says: a tap that a drag of an area around it takes away, every pointer at once, or none.
GestureInterest NativeView::getGestureInterest(const PointerEvent& down) const {
    if (!showsPicture()) {
        return Component::getGestureInterest(down);
    }

    switch (viewInteraction) {
    case platform::NativeViewsClient::Interaction::Cooperative:
        return {.tap = true};
    case platform::NativeViewsClient::Interaction::NativeFirst:
        return {.claim = true};
    case platform::NativeViewsClient::Interaction::None:
        break;
    }

    return {};
}

// A picture of a view that takes the pointer hears the mouse that hovers it and the wheel over it, as the platform view would.
bool NativeView::takesHoverAndWheel() const noexcept {
    return showsPicture() && viewInteraction != platform::NativeViewsClient::Interaction::None;
}

void NativeView::handlePointer(InputContext&, const PointerEvent& event) {
    if (!showsPicture() || viewInteraction == platform::NativeViewsClient::Interaction::None) {
        return;
    }

    platform::NativeViewClient::Pointer pointer;
    pointer.phase = ContractInput::toPhase(event.kind);
    pointer.device = convert<platform::PointerDevice>(event.device);
    pointer.id = event.id;
    pointer.button = convert<platform::EventQueueClient::MouseButton>(event.button);
    pointer.scroll = event.scroll;
    pointer.precise = event.preciseScroll;
    pointer.modifiers = convert(event.modifiers);
    platformView->sendPointer(pointer, event.framebufferPosition);
}

bool NativeView::handleKey(InputContext&, const KeyEvent& event) {
    if (!showsPicture() || event.key == input::Key::Tab || event.key == input::Key::Escape) {
        return false;
    }

    platformView->sendKey({.key = core::EnumNames<input::Key>::name(event.key), .down = event.down && !event.cancelled, .repeat = event.repeat, .modifiers = convert(event.modifiers)});
    return true;
}

bool NativeView::handleText(InputContext&, const TextEvent& event) {
    if (!showsPicture() || event.kind != TextEvent::Kind::Character) {
        return false;
    }

    typed.clear();
    core::Utf8::append(typed, event.character);
    platformView->sendText(typed);
    return true;
}

void NativeView::readParams(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    if (!value->is_object()) {
        reader.fail(name, "must be a table of the parameters of the view");
    }

    params = *value;
    paramsChanged = true;
}

core::Json NativeView::writeParams(std::string_view) const {
    return params;
}

// A node that fits its content takes the size that the view measured, and until then the size of its placeholder.
math::Vec2 NativeView::measureContent(LayoutContext& layout, const Constraints& constraints) {
    const NativeViewCompositor* views = layout.getContext().getNativeViews();
    if (fit == Fit::Content && views != nullptr && platformView != nullptr && platformView->getPreferredSize()) {
        return views->toUnits(*platformView->getPreferredSize());
    }

    auto visible = getLayoutChildren();
    return visible.empty() ? math::Vec2{} : visible.front()->measure(layout, Constraints::forWidth(constraints.getAvailableWidth()));
}

void NativeView::arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) {
    if (auto visible = getLayoutChildren(); !visible.empty()) {
        visible.front()->arrange(layout, bounds);
    }
}

// The node places its view in every frame it draws, and draws its placeholder until the view shows.
void NativeView::render(Context& context, const math::Rect2D&) {
    showView(context);
    deliverNotices(context);
    if (platformView != nullptr && paramsChanged) {
        platformView->setParams(params.dump());
        paramsChanged = false;
    }

    followFocus(context);
    if (platformView != nullptr) {
        place(context);
    }

    if (!isShowingView()) {
        if (auto visible = getLayoutChildren(); !visible.empty()) {
            visible.front()->draw(context);
        }
    }
}

// A picture of a view fills the node, inside the corners of its style, and lies under the children that the style places over it. A view that the platform places under the canvas of the window takes its shape out of what the GUI drew under it, so the view shows there.
void NativeView::paint(PaintContext& paintContext, Painter& painter) {
    const math::Rect2D& bounds = paintContext.getBounds();
    graphics2d::Shape2D shape;
    shape.bounds = bounds;
    shape.radii = getCornerRadii(bounds, paintContext.getContext().isRightToLeft());
    if (showsPicture()) {
        shape.texture = platformView->getPicture();
        painter.drawShape(shape);
        return;
    }

    const NativeViewCompositor* views = paintContext.getContext().getNativeViews();
    if (isShowingView() && views != nullptr && views->getStacking() == platform::NativeViewsClient::Stacking::Cutouts) {
        shape.color = math::Color::white();
        painter.eraseShape(shape);
    }
}

void NativeView::drawingStopped(Context& context) {
    if (platformView == nullptr) {
        return;
    }

    NativeViewCompositor* views = context.getNativeViews();
    if (views != nullptr && platformView->isShown() && mode == platform::NativeViewsClient::Mode::Layered) {
        views->noteHidden();
    }

    platformView->followFocus(std::nullopt, false);
    platformView->hide();
}

// A GUI that mounts again makes its view again, and asks once more for a view that failed.
void NativeView::mountEnded(Context&) {
    platformView.reset();
    failedRequest.reset();
    invalidatePaint();
}

// The view goes on to the node that takes the place of this one when its GUI builds it again, which keeps it if it asks for the same view.
void NativeView::saveKeptState(NodeStateStore::State& state) const {
    state.nativeView = platformView;
}

void NativeView::restoreKeptState(const NodeStateStore::State& state) {
    if (state.nativeView != nullptr) {
        platformView = state.nativeView;
        paramsChanged = true;
    }
}

void NativeView::showView(Context& context) {
    if (platformView != nullptr && !asksFor(platformView->getRequest())) {
        platformView.reset();
        invalidatePaint();
    }

    if (failedRequest && !asksFor(*failedRequest)) {
        failedRequest.reset();
    }

    if (platformView != nullptr || failedRequest || plugin.empty() || view.empty()) {
        return;
    }

    NativeViewCompositor* views = context.getNativeViews();
    if (views == nullptr || !views->isPresent()) {
        fail(context, {.code = "unsupported", .message = std::string(platform::NativeViewsClient::kAbsent)});
        return;
    }

    try {
        platformView = views->create({.plugin = plugin, .view = view, .mode = mode, .interaction = viewInteraction, .focusable = getCommon().focusable}, params.dump());
        paramsChanged = false;
    } catch (const core::ContractError& error) {
        fail(context, core::Failure::from(error));
    }
}

// A view that failed leaves the node to its placeholder until its properties ask for another view.
void NativeView::fail(Context& context, core::Failure failure) {
    platformView.reset();
    invalidatePaint();
    failedRequest = Request{.plugin = plugin, .view = view, .mode = mode, .interaction = viewInteraction, .focusable = getCommon().focusable};
    invalidateLayout();
    context.emit(*this, Failed{.code = std::move(failure.code), .message = std::move(failure.message)});
}

// An event whose data is no JSON is left out and named, and the view goes on.
void NativeView::tell(Context& context, const std::string& kind, const std::string& data) {
    try {
        const core::Json value = data.empty() ? core::Json() : core::JsonReader::parseSubject(data, std::format("event \"{}\" of the plugin \"{}\"", kind, plugin));
        context.emit(*this, Event{.kind = kind, .data = core::VariantJson::fromJson(value)});
    } catch (const std::invalid_argument& failure) {
        core::Log::error("{}", failure.what());
    }
}

void NativeView::deliverNotices(Context& context) {
    if (platformView == nullptr) {
        return;
    }

    if (platformView->takeSizeChange() && fit == Fit::Content) {
        invalidateLayout();
    }

    std::optional<core::Failure> failure;
    // clang-format off
    platformView->readNotices([&](const PlatformView::Notice& notice) {
        using Kind = platform::NativeViewsClient::EventKind;
        switch (notice.kind) {
        case Kind::Ready:
            failure = showPicture(context);
            invalidatePaint();
            if (!failure) {
                context.emit(*this, Ready{});
            }
            break;
        case Kind::Failed:
            failure = notice.failure;
            break;
        case Kind::Focused:
            if (getCommon().focusable) {
                command(context, "focus", core::Json());
            }
            break;
        case Kind::FocusNext:
        case Kind::FocusPrevious:
            context.getFocus().tabFrom(context.getId("##view"), notice.kind == Kind::FocusPrevious);
            break;
        case Kind::Blurred:
        case Kind::PreferredSize:
            break;
        case Kind::Plugin:
            tell(context, notice.name, notice.data);
            break;
        }
    });
    // clang-format on

    if (failure) {
        fail(context, std::move(*failure));
    }
}

// A view that the node draws as a picture shows the frames of the video stream that the platform named, which the engine uploads at the start of every frame. Returns the failure of a stream that the plugin has not opened.
std::optional<core::Failure> NativeView::showPicture(Context& context) {
    if (mode == platform::NativeViewsClient::Mode::Layered) {
        return std::nullopt;
    }

    NativeViewCompositor* views = context.getNativeViews();
    const std::string& stream = platformView->getStream();
    std::optional<graphics::Texture> found = views != nullptr ? views->findPicture(plugin, stream) : std::nullopt;
    if (!found) {
        return core::Failure{.message = "The plugin \"" + plugin + "\" shows the view \"" + view + "\" in the video stream \"" + stream + "\", which it has not opened. Open the stream before the view reports that it is ready."};
    }

    platformView->setPicture(*found);
    return std::nullopt;
}

// The view lies where the node drew, with the transforms and the clip around it and its place among the nodes of its GUI, which the compositor reads once every GUI drew.
void NativeView::place(Context& context) {
    NativeViewCompositor* views = context.getNativeViews();
    const DisplayList* list = context.getDisplayList();
    if (views == nullptr || list == nullptr || list->isEmpty()) {
        return;
    }

    const math::Rect2D& bounds = getBounds();
    NativeViewCompositor::Placement placement{.bounds = bounds, .reshape = context.getReshape(), .clip = context.getClip(), .entry = list->getEntries().size() - 1, .exclusive = exclusive, .picture = mode != platform::NativeViewsClient::Mode::Layered, .radii = getCornerRadii(bounds, context.isRightToLeft()), .cut = context.getBackend().getCut()};

    // The areas around the node that a finger drags, such as a list that scrolls or a sheet, take a drag along their axes from a view that cooperates with them.
    const PointerEvent down{.kind = PointerEvent::Kind::Down, .device = PointerEvent::Device::Touch};
    for (const Component* around = getAround(); around != nullptr; around = around->getAround()) {
        const GestureInterest interest = around->getGestureInterest(down);
        placement.dragsHorizontally = placement.dragsHorizontally || interest.scrollsHorizontally || interest.pansHorizontally;
        placement.dragsVertically = placement.dragsVertically || interest.scrollsVertically || interest.pansVertically;
    }

    views->place(platformView, *this, *list, placement);
}

// A view that shows and takes the focus is a control of the focus of its GUI, whose ring shows around the picture of a view that the GUI draws, while a view that lies in the window shows the focus of its own controls.
void NativeView::followFocus(Context& context) {
    if (platformView == nullptr) {
        return;
    }

    FocusNavigator& focus = context.getFocus();
    const TargetId target = context.getId("##view");
    const math::Rect2D& bounds = getBounds();
    const bool takesFocus = getCommon().focusable && isShowingView();
    if (takesFocus) {
        focus.addTarget(target, bounds);
        if (takeFocusRequest()) {
            Widgets::focusItem(context, target, bounds);
        }

        if (showsPicture()) {
            Widgets::showFocusRing(context, bounds, target, getCornerRadii(bounds, context.isRightToLeft())[0]);
        }
    }

    const bool held = takesFocus && focus.getFocusedTarget() == target;
    const auto entry = focus.isTabbedBackward(target) ? platform::NativeViewClient::FocusEntry::Last : platform::NativeViewClient::FocusEntry::First;
    platformView->followFocus(held ? std::optional(entry) : std::nullopt, focus.isRingVisible());
}

bool NativeView::asksFor(const Request& request) const noexcept {
    return request.plugin == plugin && request.view == view && request.mode == mode && request.interaction == viewInteraction && request.focusable == getCommon().focusable;
}

bool NativeView::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    if (!isShowingView() || showsPicture()) {
        return false;
    }

    element.role = platform::AccessibilityElement::Role::Group;
    element.nativeView = platformView->getId();
    return true;
}

void NativeView::describeInspection(core::Json& details) const {
    details["plugin"] = plugin;
    details["view"] = view;
    details["mode"] = core::EnumNames<platform::NativeViewsClient::Mode>::name(mode);
    details["interaction"] = core::EnumNames<platform::NativeViewsClient::Interaction>::name(viewInteraction);
    details["exclusive"] = exclusive;
    if (const std::optional<std::uint64_t> viewId = getViewId()) {
        details["number"] = *viewId;
    }

    if (platformView != nullptr && platformView->isShown()) {
        const platform::NativeViewClient::Frame& frame = platformView->getPlacedFrame();
        details["frame"] = writeRect(frame.rect);
        details["clip"] = writeRect(frame.clip);
        details["layer"] = frame.layer;
        details["opacity"] = frame.opacity;
        core::Json regions = core::Json::array();
        for (const HaylenRect& region : frame.touchRegions) {
            regions.push_back(writeRect({region.x, region.y, region.width, region.height}));
        }

        details["touchRegions"] = std::move(regions);
        if (!platformView->getOverlayBand().isEmpty()) {
            details["overlay"] = writeRect(platformView->getOverlayBand());
        }
    }

    if (failedRequest) {
        details["state"] = "failed";
    } else if (showsPicture()) {
        details["state"] = "picture";
    } else if (isShowingView()) {
        details["state"] = "shown";
    } else {
        details["state"] = "waiting";
    }
}

core::Json NativeView::writeRect(const math::Rect2D& rect) {
    return {{"x", rect.x}, {"y", rect.y}, {"width", rect.width}, {"height", rect.height}};
}

bool NativeView::isShowingView() const noexcept {
    return platformView != nullptr && platformView->isReady();
}

// A view has round corners, so a corner of the style whose radii differ along the axes takes the shorter one, which keeps the view inside the corner.
std::array<float, 4> NativeView::getCornerRadii(const math::Rect2D& bounds, bool rightToLeft) const noexcept {
    const std::array<math::Vec2, 4> corners = getStyle().getNode().radius.resolve({bounds.width, bounds.height}, rightToLeft);
    std::array<float, 4> radii{};
    for (std::size_t index = 0; index < corners.size(); ++index) {
        radii[index] = std::min(corners[index].x, corners[index].y);
    }

    return radii;
}

bool NativeView::showsPicture() const noexcept {
    return isShowingView() && platformView->getPicture().isValid();
}

platform::NativeViewClient::Modifiers NativeView::convert(input::KeyModifiers modifiers) noexcept {
    return {.shift = modifiers.shift, .control = modifiers.control, .alt = modifiers.alt, .super = modifiers.super};
}

} // namespace haylen::ui
