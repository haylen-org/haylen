#include <span>

#include "haylen/core/AppPlugins.hpp"

// The CMake project of the sample links no plugin of the contract into its app, while the tooling writes this list from the engine parts of the plugins of `haylen.json`.
std::span<const haylen::core::AppPlugins::Entry> haylen::core::AppPlugins::getEntries() {
    return {};
}

// The sample draws in 2D alone, so it links no optional plugin of the engine, while the tooling writes this list from the plugins that the `engine` section of `haylen.json` keeps.
std::span<const haylen::core::AppPlugins::BuiltIn> haylen::core::AppPlugins::getBuiltIns() {
    return {};
}
