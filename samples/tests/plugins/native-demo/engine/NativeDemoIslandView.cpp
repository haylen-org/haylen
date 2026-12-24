#include "NativeDemoIslandView.hpp"

#include <chrono>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Contract.hpp"
#include "NativeDemoPicture.hpp"

namespace native_demo_plugin {

const HaylenPlatformNativeViewContentTable NativeDemoIslandView::kTable{&NativeDemoIslandView::getWindow, &NativeDemoIslandView::getAccessible, &NativeDemoIslandView::setParams, &NativeDemoIslandView::setVisible, &NativeDemoIslandView::pointer, &NativeDemoIslandView::key, &NativeDemoIslandView::text, &NativeDemoIslandView::focus, &NativeDemoIslandView::release};

NativeDemoIslandView::NativeDemoIslandView(const NativeDemoServices& contract, haylen::core::ContractCallback events, std::string_view modeName) : services(contract), listener(std::move(events)), mode(modeName) {}

// The stream of a view takes the number of the view in its name, and a stream of the same name that an earlier app of the process opened serves the view again.
HaylenResult NativeDemoIslandView::make(const NativeDemoServices& services, const HaylenPlatformNativeViewMakerRequest& request, haylen::core::ContractCallback events, HaylenObject* result, HaylenError* error) {
    const bool streamed = request.mode == HAYLEN_PLATFORM_NATIVE_VIEWS_MODE_STREAM;
    std::unique_ptr<NativeDemoIslandView> view(new NativeDemoIslandView(services, std::move(events), streamed ? "stream" : "layered"));
    NativeDemoIslandView* made = view.get();
    if (!streamed) {
        // clang-format off
        view->window = std::make_unique<NativeDemoIslandWindow>(request.parent, NativeDemoIslandWindow::Listener{
            .tapped = [made] { made->answer([made] { made->tap(); }); },
            .left = [made](bool forward) {
                const std::uint32_t kind = forward ? HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_KIND_FOCUS_NEXT : HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_KIND_FOCUS_PREVIOUS;
                made->answer([made, kind] { made->report(kind); });
            },
        });
        // clang-format on
        *result = {&kTable, view.release()};
        return HAYLEN_RESULT_OK;
    }

    const std::string name = "view-" + std::to_string(request.id);
    const std::optional<HaylenObject> stream = services.openVideo(name, HAYLEN_PLATFORM_STREAMS_PIXEL_FORMAT_BGRA8, NativeDemoPicture::kVideoWidth, NativeDemoPicture::kVideoHeight);
    if (!stream) {
        return Contract::fail(error, HAYLEN_RESULT_FAILED, "The video stream of the island view of Native Demo could not open.");
    }

    view->player = std::jthread([made, video = *stream](const std::stop_token& stop) { made->play(stop, video); });
    view->report(HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_KIND_READY, name);
    *result = {&kTable, view.release()};
    return HAYLEN_RESULT_OK;
}

std::uint64_t NativeDemoIslandView::getWindow(void* self) {
    const auto& view = *static_cast<const NativeDemoIslandView*>(self);
    return view.window != nullptr ? view.window->getHandle() : 0;
}

// The island draws its pictures alone, so it has no accessible tree of its own.
HaylenString NativeDemoIslandView::getAccessible(void*) {
    return {};
}

// The island takes no parameters.
void NativeDemoIslandView::setParams(void*, HaylenString) {}

void NativeDemoIslandView::setVisible(void* self, bool visible) {
    auto& view = *static_cast<NativeDemoIslandView*>(self);
    if (view.window != nullptr) {
        view.window->setRunning(visible);
        return;
    }

    {
        const std::scoped_lock lock(view.mutex);
        view.shown = visible;
    }

    view.wake.notify_all();
}

// A pointer that lifts over the picture of the stream is a tap, as a click is on the child window.
HaylenResult NativeDemoIslandView::pointer(void* self, const HaylenPlatformNativeViewPointer* pointer, HaylenError* error) {
    // clang-format off
    return Contract::guard(error, [&] {
        if (pointer->kind == HAYLEN_PLATFORM_NATIVE_VIEW_POINTER_KIND_UP) {
            static_cast<const NativeDemoIslandView*>(self)->tap();
        }

        return HAYLEN_RESULT_OK;
    });
    // clang-format on
}

// The island has no control that takes a key or a text.
HaylenResult NativeDemoIslandView::key(void*, const HaylenPlatformNativeViewKey*, HaylenError*) {
    return HAYLEN_RESULT_OK;
}

void NativeDemoIslandView::text(void*, HaylenString) {}

void NativeDemoIslandView::focus(void* self, std::uint32_t) {
    const auto& view = *static_cast<const NativeDemoIslandView*>(self);
    if (view.window != nullptr) {
        view.window->focus();
    }
}

void NativeDemoIslandView::release(void* self) {
    delete static_cast<NativeDemoIslandView*>(self);
}

void NativeDemoIslandView::report(std::uint32_t kind, std::string_view name, std::string_view data) const {
    HaylenPlatformNativeViewsEvent event{};
    event.header.type = HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_TYPE;
    event.kind = kind;
    event.name = Contract::text(name);
    event.data = Contract::text(data);
    listener.invoke(event.header);
}

void NativeDemoIslandView::tap() const {
    const std::string data = R"({"mode":")" + mode + R"("})";
    report(HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_KIND_PLUGIN, "tapped", data);
}

// The frame follows the clock, so the island goes on from the time of the clock when the view shows again.
void NativeDemoIslandView::play(const std::stop_token& stop, HaylenObject stream) {
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(NativeDemoPicture::kVideoWidth) * NativeDemoPicture::kVideoHeight * 4);
    const auto started = std::chrono::steady_clock::now();
    std::unique_lock lock(mutex);
    while (wake.wait(lock, stop, [this] { return shown; }) && !stop.stop_requested()) {
        const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - started;
        const int frame = static_cast<int>(elapsed.count() * NativeDemoPicture::kFramesPerSecond);
        lock.unlock();
        NativeDemoPicture::drawIsland(pixels, NativeDemoPicture::kVideoWidth, NativeDemoPicture::kVideoHeight, frame, true);
        NativeDemoServices::pushVideo(stream, pixels, NativeDemoPicture::kVideoWidth, NativeDemoPicture::kVideoHeight, NativeDemoPicture::kVideoWidth * 4, elapsed.count());
        lock.lock();

        const std::chrono::duration<double> due(static_cast<double>(frame + 1) / NativeDemoPicture::kFramesPerSecond);
        wake.wait_until(lock, stop, started + std::chrono::duration_cast<std::chrono::steady_clock::duration>(due), [] { return false; });
    }
}

} // namespace native_demo_plugin
