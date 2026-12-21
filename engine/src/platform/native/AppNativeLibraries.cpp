#include "haylen/platform/native/AppNativeLibraries.hpp"

namespace haylen::platform {

// The players of the SDK link no native library of an app, so they load the libraries of the app at run time.
void AppNativeLibraries::add(NativeLibraries&) {}

} // namespace haylen::platform
