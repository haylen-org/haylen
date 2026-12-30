#include "ui/native/PlatformView.hpp"

#include <functional>
#include <utility>

#include "haylen/core/ContractCallback.hpp"

namespace haylen::ui {

// The callback reaches the view only while it lives, so a platform that reports after its node let the view go changes nothing.
std::shared_ptr<PlatformView> PlatformView::create(const platform::NativeViewsClient& views, std::uint64_t id, Request request, std::string_view params, std::uint32_t output) {
    auto made = std::make_shared<PlatformView>(id, std::move(request), params);
    // clang-format off
    std::function<void(const platform::NativeViewsClient::Event&)> report = [living = std::weak_ptr<PlatformView>(made)](const platform::NativeViewsClient::Event& event) {
        if (const std::shared_ptr<PlatformView> target = living.lock()) {
            target->apply(event);
        }
    };
    // clang-format on
    const PlatformView& asked = *made;
    const platform::NativeViewsClient::Options options{.id = id, .plugin = asked.request.plugin, .view = asked.request.view, .params = params, .mode = asked.request.mode, .interaction = asked.request.interaction, .focusable = asked.request.focusable, .output = output};
    made->client = views.create(core::ContractCallback::make(std::move(report)), options);
    return made;
}

PlatformView::~PlatformView() {
    if (client.isPresent()) {
        client.release();
    }
}

void PlatformView::update(const platform::NativeViewClient::Frame& frame) {
    send(frame);
}

void PlatformView::hide() {
    if (shown) {
        send({.visible = false});
    }
}

void PlatformView::setParams(std::string_view value) {
    if (params == value) {
        return;
    }

    params = value;
    guard([&] { client.setParams(params); });
}

bool PlatformView::moves(const platform::NativeViewClient::Frame& frame) const noexcept {
    if (!frame.visible) {
        return shown;
    }

    const bool placedAlike = frame.rect == placed.rect && frame.linear == placed.linear && frame.translation == placed.translation && frame.clip == placed.clip;
    return !shown || !placedAlike || frame.radii != placed.radii || frame.opacity != placed.opacity || frame.layer != placed.layer;
}

// A frame that the platform cannot show, such as a transform that its views do not take, fails the view, so its node shows the placeholder.
void PlatformView::send(const platform::NativeViewClient::Frame& frame) {
    // clang-format off
    guard([&] {
        client.update(frame);
        shown = frame.visible;
        if (frame.visible) {
            placed = frame;
            placedTouchRegions.assign(frame.touchRegions.begin(), frame.touchRegions.end());
            placed.touchRegions = placedTouchRegions;
        }
    });
    // clang-format on
}

// The transform of a frame scales along the axes and moves, so the point goes back through it to the rectangle of the view before its transform.
void PlatformView::sendPointer(platform::NativeViewClient::Pointer pointer, math::Vec2 windowPosition) {
    const math::Vec2 scale{placed.linear.x, placed.linear.w};
    const math::Vec2 moved = windowPosition - placed.translation;
    const math::Vec2 unturned{scale.x != 0.0F ? moved.x / scale.x : 0.0F, scale.y != 0.0F ? moved.y / scale.y : 0.0F};
    pointer.position = unturned - placed.rect.getMin();
    guard([&] { client.pointer(pointer); });
}

void PlatformView::sendKey(const platform::NativeViewClient::Key& key) {
    guard([&] { client.key(key); });
}

void PlatformView::followFocus(std::optional<platform::NativeViewClient::FocusEntry> entry, bool ringVisible) noexcept {
    const bool shows = entry && ringVisible;
    const bool arrived = entry && !guiFocused;
    const bool shownAgain = shows && !ringShown;
    if ((arrived || shownAgain) && !keyboard) {
        keyboard = true;
        client.focus(*entry);
    } else if (!entry && guiFocused && keyboard) {
        keyboard = false;
        client.blur();
    }

    guiFocused = entry.has_value();
    ringShown = shows;
}

void PlatformView::fail(const core::Failure& failure) {
    apply({.kind = platform::NativeViewsClient::EventKind::Failed, .code = failure.code, .message = failure.message});
}

// A view that failed reports nothing more, so what its platform sends after that is dropped.
void PlatformView::apply(const platform::NativeViewsClient::Event& event) {
    if (failed) {
        return;
    }

    using Kind = platform::NativeViewsClient::EventKind;
    switch (event.kind) {
    case Kind::Ready:
        ready = true;
        stream = event.name;
        notices.push_back({.kind = event.kind});
        break;
    case Kind::Failed:
        failed = true;
        ready = false;
        notices.push_back({.kind = event.kind, .failure = {.code = std::string(event.code.empty() ? core::Failure::kFailed : event.code), .message = std::string(event.message)}});
        break;
    case Kind::PreferredSize:
        preferredSize = event.size;
        sizeChanged = true;
        break;
    case Kind::Focused:
        keyboard = true;
        notices.push_back({.kind = event.kind});
        break;
    case Kind::Blurred:
    case Kind::FocusNext:
    case Kind::FocusPrevious:
        keyboard = false;
        notices.push_back({.kind = event.kind});
        break;
    case Kind::Plugin:
        notices.push_back({.kind = event.kind, .name = std::string(event.name), .data = std::string(event.data)});
        break;
    }
}

} // namespace haylen::ui
