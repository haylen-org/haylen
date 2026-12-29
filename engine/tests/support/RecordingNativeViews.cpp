#include "support/RecordingNativeViews.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

namespace haylen::test {

RecordingNativeViews::View::View(platform::NativeViewsClient::Options asked, core::ContractCallback events) : id(asked.id), view(asked.view), mode(asked.mode), params(asked.params), output(asked.output), callback(std::move(events)) {}

// The regions go into storage that the next frame reuses, so a frame of as many regions as the last allocates nothing.
void RecordingNativeViews::View::update(const platform::NativeViewClient::Frame& value) {
    frame = value;
    touchRegions.assign(value.touchRegions.begin(), value.touchRegions.end());
    frame.touchRegions = touchRegions;
    ++frames;
}

void RecordingNativeViews::View::setParams(std::string_view value) noexcept {
    params = value;
    ++paramChanges;
}

void RecordingNativeViews::View::pointer(const platform::NativeViewClient::Pointer& value) {
    pointers.push_back(value);
}

// A key that goes up is named with a dash in front, so a test reads the presses and the releases in their order.
void RecordingNativeViews::View::key(const platform::NativeViewClient::Key& value) {
    keys.push_back((value.down ? "" : "-") + std::string(value.key));
}

void RecordingNativeViews::View::text(std::string_view value) noexcept {
    typed += value;
}

void RecordingNativeViews::View::focus(platform::NativeViewClient::FocusEntry entry) noexcept {
    focusMoves.emplace_back(core::EnumNames<platform::NativeViewClient::FocusEntry>::name(entry));
}

void RecordingNativeViews::View::blur() noexcept {
    focusMoves.emplace_back("blur");
}

void RecordingNativeViews::View::release() noexcept {
    released = true;
    callback.release();
}

void RecordingNativeViews::View::report(const platform::NativeViewsClient::Event& event) {
    const HaylenPlatformNativeViewsEvent value = platform::NativeViewsClient::Event::toC(event);
    callback.invoke(value.header);
}

void RecordingNativeViews::Overlay::update(const platform::NativeOverlayClient::Frame& value) {
    frame = value;
}

platform::GpuSurface RecordingNativeViews::Overlay::getSurface() noexcept {
    const auto width = static_cast<std::int32_t>(frame.rect.width);
    const auto height = static_cast<std::int32_t>(frame.rect.height);
    return {.kind = gpu::SurfaceKind::Gl, .width = width, .height = height, .windowWidth = width, .windowHeight = height, .sampleCount = 1, .transparent = true, .detached = true};
}

void RecordingNativeViews::Overlay::release() noexcept {
    released = true;
}

platform::NativeOverlayClient RecordingNativeViews::openOverlay(std::uint32_t output) {
    return overlays.emplace_back(std::make_unique<Overlay>(output))->getClient();
}

platform::NativeViewClient RecordingNativeViews::create(HaylenCallback events, const platform::NativeViewsClient::Options& options) {
    View& made = *views.emplace_back(std::make_unique<View>(options, core::ContractCallback(events)));
    if (std::ranges::find(names, options.view) == names.end()) {
        made.report({.kind = platform::NativeViewsClient::EventKind::Failed, .code = "notFound", .message = "The plugin added no view of this name."});
    } else {
        const bool picture = options.mode != platform::NativeViewsClient::Mode::Layered;
        made.report({.kind = platform::NativeViewsClient::EventKind::Ready, .name = picture ? options.view : std::string_view()});
    }

    return made.getClient();
}

RecordingNativeViews::View& RecordingNativeViews::getLast() const {
    if (views.empty()) {
        throw std::logic_error("The engine made no native view.");
    }

    return *views.back();
}

} // namespace haylen::test
