#include <span>

#include "haylen/core/AppPlugins.hpp"
#include "haylen/platform/native/AppNativeLibraries.hpp"

// The program of the headless player is an executable of its own, so it defines the lists that `haylen_add_app` writes for an app that names `PLUGINS`.
std::span<const haylen::core::AppPlugins::Entry> haylen::core::AppPlugins::getEntries() {
    return {};
}

std::span<const haylen::core::AppPlugins::BuiltIn> haylen::core::AppPlugins::getBuiltIns() {
    return {};
}

void haylen::platform::AppNativeLibraries::add(haylen::platform::NativeLibraries&) {}
