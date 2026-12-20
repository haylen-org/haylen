#include "haylen/core/AppPlugins.hpp"

namespace haylen::core {

// The players of the SDK link no plugin of an app, so they add only the plugins of the libraries that the file of `--plugins` names.
std::span<const AppPlugins::Entry> AppPlugins::getEntries() {
    return {};
}

} // namespace haylen::core
