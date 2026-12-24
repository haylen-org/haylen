#pragma once

#include <haylen/contract/HaylenContract.h>
#include <haylen/contract/c/HaylenPlatform.h>

#include "NativeDemoServices.hpp"

namespace native_demo_plugin {

// The native views of the demo on Windows and Linux, the same views as on the other platforms, which the desktop half adds to `haylen.platform.NativeViewMakers`: `video`, the moving island of `NativeDemoIslandView`, and `page`, a page of the plugin in a web view, which fails on the desktops, since their systems hold no web view that a plugin places in the window of an app without a library of its own.
class NativeDemoViews final {
  public:
    explicit NativeDemoViews(const NativeDemoServices& contract) : services(contract) {}

    HaylenResult add(HaylenError* error);

  private:
    static HaylenResult makeIsland(void* self, const HaylenPlatformNativeViewMakerRequest* request, HaylenCallback events, HaylenObject* result, HaylenError* error);
    static HaylenResult makePage(void* self, const HaylenPlatformNativeViewMakerRequest* request, HaylenCallback events, HaylenObject* result, HaylenError* error);

    static const HaylenPlatformNativeViewMakerTable kIslandTable;
    static const HaylenPlatformNativeViewMakerTable kPageTable;

    const NativeDemoServices& services;
};

} // namespace native_demo_plugin
