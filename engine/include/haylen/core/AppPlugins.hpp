#pragma once

#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"

namespace haylen::core {

// The plugins of the contract that the executable of an app links in, which every engine of the app adds through `PluginSet::add` after the built-ins and before `Application::configurePlugins`, so the `remove` and `choose` of the section `engine` of `haylen.json` apply to them as to every plugin. The executable defines `getEntries` once, as it defines `Application::create`: the generated project of an app lists the plugins of its native libraries, and the players of the SDK list none, since they load the libraries of the plugins of the app that the file of `--plugins` names.
class AppPlugins final {
  public:
    struct Entry {
        std::string_view id;
        HaylenPluginEntry entry = nullptr;
    };

    // Defined by the executable, not by the engine.
    [[nodiscard]] static std::span<const Entry> getEntries();
};

} // namespace haylen::core
