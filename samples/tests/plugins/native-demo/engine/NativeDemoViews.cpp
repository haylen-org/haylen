#include "NativeDemoViews.hpp"

#include <utility>

#include <haylen/core/ContractCallback.hpp>

#include "Contract.hpp"
#include "NativeDemoIslandView.hpp"

namespace native_demo_plugin {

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
    haylen::core::ContractCallback listener(events);
    const auto& views = *static_cast<const NativeDemoViews*>(self);
    // clang-format off
    return Contract::guard(error, [&] {
        *result = NativeDemoIslandView::make(views.services, *request, std::move(listener));
        return HAYLEN_RESULT_OK;
    });
    // clang-format on
}

// The maker owns the callback once the call arrives, so the failure releases it.
HaylenResult NativeDemoViews::makePage(void*, const HaylenPlatformNativeViewMakerRequest*, HaylenCallback events, HaylenObject*, HaylenError* error) {
    const haylen::core::ContractCallback listener(events);
    return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, "The systems of the desktops hold no web view that a plugin places in the window of an app without a library of its own, so the page of Native Demo shows only on Apple platforms, Android and the web.");
}

} // namespace native_demo_plugin
