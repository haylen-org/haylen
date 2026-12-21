#include "haylen/ui/native/NativeView.hpp"

#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/DisplayList.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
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
    builder.choice<&NativeView::interaction>("interaction", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.property<&NativeView::exclusive>("exclusive", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.choice<&NativeView::fit>("fit", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.property<&NativeView::focusable>("focusable", {.invalidation = Invalidation::kAccessibility, .flags = inspected});
    builder.event<Ready>();
    builder.event<Failed>();
    builder.event<PluginEvent>();
}

std::optional<std::uint64_t> NativeView::getViewId() const noexcept {
    return platformView != nullptr ? std::optional<std::uint64_t>(platformView->getId()) : std::nullopt;
}

// The view takes the pointer that lands on the node, unless it takes none and leaves it to the GUI under it.
PointerCoverage NativeView::getPointerCoverage() const noexcept {
    if (isShowingView() && interaction != platform::NativeViewsClient::Interaction::None) {
        return PointerCoverage::Take;
    }

    return Component::getPointerCoverage();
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

    const bool nowFocused = getInteraction().has(InteractionState::State::Focused);
    if (platformView != nullptr && focusable && nowFocused && !focused) {
        platformView->focus();
    }

    focused = nowFocused;
    if (platformView != nullptr) {
        place(context);
    }

    if (!isShowingView()) {
        if (auto visible = getLayoutChildren(); !visible.empty()) {
            visible.front()->draw(context);
        }
    }
}

void NativeView::drawingStopped(Context&) {
    if (platformView != nullptr) {
        platformView->hide();
    }
}

// The view goes on to the node that takes the place of this one when its GUI builds it again, which keeps it if it asks for the same view.
void NativeView::saveKeptState(NodeStateStore::State& state) const {
    state.nativeView = platformView;
}

void NativeView::restoreKeptState(const NodeStateStore::State& state) {
    if (state.nativeView != nullptr) {
        platformView = state.nativeView;
    }
}

void NativeView::showView(Context& context) {
    if (platformView != nullptr && !asksFor(platformView->getRequest())) {
        platformView.reset();
    }

    if (failedRequest && !asksFor(*failedRequest)) {
        failedRequest.reset();
    }

    if (platformView != nullptr || failedRequest || plugin.empty() || view.empty()) {
        return;
    }

    NativeViewCompositor* views = context.getNativeViews();
    if (views == nullptr || !views->isPresent()) {
        fail(context, std::string(platform::NativeViewsClient::kAbsent));
        return;
    }

    try {
        platformView = views->create({.plugin = plugin, .view = view, .mode = mode, .interaction = interaction, .focusable = focusable}, params.dump());
        paramsChanged = false;
    } catch (const core::ContractError& error) {
        fail(context, error.what());
    }
}

// A view that failed leaves the node to its placeholder until its properties ask for another view.
void NativeView::fail(Context& context, std::string message) {
    platformView.reset();
    failedRequest = Request{.plugin = plugin, .view = view, .mode = mode, .interaction = interaction, .focusable = focusable};
    invalidateLayout();
    context.emit(*this, Failed{.message = std::move(message)});
}

void NativeView::deliverNotices(Context& context) {
    if (platformView == nullptr) {
        return;
    }

    if (platformView->takeSizeChange() && fit == Fit::Content) {
        invalidateLayout();
    }

    std::optional<std::string> failure;
    // clang-format off
    platformView->readNotices([&](const PlatformView::Notice& notice) {
        using Kind = platform::NativeViewsClient::EventKind;
        switch (notice.kind) {
        case Kind::Ready:
            context.emit(*this, Ready{});
            break;
        case Kind::Failed:
            failure = notice.data;
            break;
        case Kind::Focused:
            if (focusable) {
                command(context, "focus", core::Json());
            }
            break;
        case Kind::Blurred:
        case Kind::PreferredSize:
            break;
        case Kind::Plugin:
            context.emit(*this, PluginEvent{.kind = notice.name, .data = notice.data});
            break;
        }
    });
    // clang-format on

    if (failure) {
        fail(context, std::move(*failure));
    }
}

// The view lies where the node drew, with the transforms and the clip around it and its place among the nodes of its GUI, which the compositor reads once every GUI drew.
void NativeView::place(Context& context) {
    NativeViewCompositor* views = context.getNativeViews();
    const DisplayList* list = context.getDisplayList();
    if (views == nullptr || list == nullptr || list->isEmpty()) {
        return;
    }

    const NativeViewCompositor::Placement placement{.bounds = getBounds(), .reshape = context.getReshape(), .clip = context.getClip(), .entry = list->getEntries().size() - 1, .exclusive = exclusive};
    views->place(platformView, *this, *list, placement);
}

bool NativeView::asksFor(const Request& request) const noexcept {
    return request.plugin == plugin && request.view == view && request.mode == mode && request.interaction == interaction && request.focusable == focusable;
}

bool NativeView::isShowingView() const noexcept {
    return platformView != nullptr && platformView->isReady();
}

} // namespace haylen::ui
