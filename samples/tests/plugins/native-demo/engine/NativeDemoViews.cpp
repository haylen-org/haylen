#include "NativeDemoViews.hpp"

#include <utility>

#include "Contract.hpp"
#include "HeldCallback.hpp"
#include "NativeDemoIslandView.hpp"

namespace native_demo {

const HaylenPlatformNativeViewMakerTable NativeDemoViews::kIslandTable{&NativeDemoViews::makeIsland};
const HaylenPlatformNativeViewMakerTable NativeDemoViews::kPageTable{&NativeDemoViews::makePage};

HaylenResult NativeDemoViews::add(HaylenError* error) {
    const HaylenResult island = services.addViewMaker("video", {&kIslandTable, this}, error);
    if (island != HAYLEN_RESULT_OK) {
        return island;
    }

    return services.addViewMaker("page", {&kPageTable, this}, error);
}

HaylenResult NativeDemoViews::makeIsland(void* self, const HaylenPlatformNativeViewMakerRequest* request, HaylenCallback events, HaylenObject* result, HaylenError* error) {
    HeldCallback listener(events);
    const auto& views = *static_cast<const NativeDemoViews*>(self);
    return Contract::guard(error, [&] { return NativeDemoIslandView::make(views.services, *request, std::move(listener), result, error); });
}

// The maker owns the callback once the call arrives, so the failure releases it.
HaylenResult NativeDemoViews::makePage(void* self, const HaylenPlatformNativeViewMakerRequest* request, HaylenCallback events, HaylenObject* result, HaylenError* error) {
    static_cast<void>(self);
    static_cast<void>(request);
    static_cast<void>(result);
    const HeldCallback listener(events);
    return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, "The systems of the desktops hold no web view that a plugin places in the window of an app without a library of its own, so the page of Native Demo shows only on Apple platforms, Android and the web.");
}

} // namespace native_demo
