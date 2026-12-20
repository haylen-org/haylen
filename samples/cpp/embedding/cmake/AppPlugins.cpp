#include <span>

#include "haylen/core/AppPlugins.hpp"

// The CMake project of the sample links no plugin of the contract into its app, while the tooling writes this list from the engine parts of the plugins of `haylen.json`.
std::span<const haylen::core::AppPlugins::Entry> haylen::core::AppPlugins::getEntries() {
    return {};
}
