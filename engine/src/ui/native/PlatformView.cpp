#include "ui/native/PlatformView.hpp"

#include <functional>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::ui {

// The callback reaches the view only while it lives, so a platform that reports after its node let the view go changes nothing.
std::shared_ptr<PlatformView> PlatformView::create(const platform::NativeViewsClient& views, std::uint64_t id, Request request, std::string_view params) {
    auto made = std::make_shared<PlatformView>(id, std::move(request));
    // clang-format off
    std::function<void(const platform::NativeViewsClient::Event&)> report = [living = std::weak_ptr<PlatformView>(made)](const platform::NativeViewsClient::Event& event) {
        if (const std::shared_ptr<PlatformView> target = living.lock()) {
            target->apply(event);
        }
    };
    // clang-format on
    const PlatformView& asked = *made;
    const platform::NativeViewsClient::Options options{.id = id, .plugin = asked.request.plugin, .view = asked.request.view, .params = params, .mode = asked.request.mode, .interaction = asked.request.interaction, .focusable = asked.request.focusable};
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

// A frame that the platform cannot show, such as a transform that its views do not take, fails the view with the sentence of the platform, so its node shows the placeholder.
void PlatformView::send(const platform::NativeViewClient::Frame& frame) {
    if (failed) {
        return;
    }

    try {
        client.update(frame);
        shown = frame.visible;
    } catch (const core::ContractError& error) {
        apply({.kind = platform::NativeViewsClient::EventKind::Failed, .text = error.what()});
    }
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
        notices.push_back({.kind = event.kind});
        break;
    case Kind::Failed:
        failed = true;
        ready = false;
        notices.push_back({.kind = event.kind, .data = std::string(event.text)});
        break;
    case Kind::PreferredSize:
        preferredSize = event.size;
        sizeChanged = true;
        break;
    case Kind::Focused:
    case Kind::Blurred:
        notices.push_back({.kind = event.kind});
        break;
    case Kind::Plugin:
        notices.push_back({.kind = event.kind, .name = std::string(event.name), .data = std::string(event.data)});
        break;
    }
}

} // namespace haylen::ui
