#include "support/RecordingNativeViews.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace haylen::test {

RecordingNativeViews::View::View(platform::NativeViewsClient::Options asked, core::ContractCallback events) : id(asked.id), view(asked.view), mode(asked.mode), params(asked.params), callback(std::move(events)) {}

// The regions go into storage that the next frame reuses, so a frame of as many regions as the last allocates nothing.
void RecordingNativeViews::View::update(const platform::NativeViewClient::Frame& value) {
    frame = value;
    touchRegions.assign(value.touchRegions.begin(), value.touchRegions.end());
    frame.touchRegions = touchRegions;
    ++frames;
}

void RecordingNativeViews::View::setParams(std::string_view value) noexcept {
    params = value;
}

void RecordingNativeViews::View::focus() noexcept {
    ++focuses;
}

void RecordingNativeViews::View::release() noexcept {
    released = true;
    callback.release();
}

void RecordingNativeViews::View::report(const platform::NativeViewsClient::Event& event) {
    const HaylenPlatformNativeViewsEvent value = platform::NativeViewsClient::Event::toC(event);
    callback.invoke(value.header);
}

platform::NativeViewClient RecordingNativeViews::create(HaylenCallback events, const platform::NativeViewsClient::Options& options) {
    View& made = *views.emplace_back(std::make_unique<View>(options, core::ContractCallback(events)));
    if (std::ranges::find(names, options.view) == names.end()) {
        made.report({.kind = platform::NativeViewsClient::EventKind::Failed, .text = "The plugin added no view of this name."});
    } else {
        made.report({.kind = platform::NativeViewsClient::EventKind::Ready});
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
