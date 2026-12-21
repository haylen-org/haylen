#include "haylen/platform/native/AppNativeLibraries.hpp"

// The CMake project of the sample links no native library into its app, while the tooling writes this list from the native libraries of `haylen.json` that the app links statically.
void haylen::platform::AppNativeLibraries::add(haylen::platform::NativeLibraries&) {}
