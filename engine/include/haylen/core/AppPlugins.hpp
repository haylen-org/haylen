#pragma once

#include <memory>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::core {

// The plugins that the executable of an app links in: the optional built-in plugins of the engine at their places among the built-ins of every engine, and the plugins of the contract. A plugin of the engine scope joins every engine through `PluginSet::add` after the built-ins and before `Application::configurePlugins`, so the `remove` and `choose` of the section `engine` of `haylen.json` apply to it as to every plugin. A plugin of the process scope joins the plugins of the process after the plugin of the runtime and before `Application::configureProcess`, as the process launches and before any package opens, so the choices of `haylen.json` that name it travel with its entry. The executable defines `getBuiltIns` and `getEntries` once, as it defines `Application::create`: the generated project of an app lists the optional built-in plugins that the app keeps and the plugins of its native libraries, and the players of the SDK list every optional built-in plugin of the SDK and no plugin of an app, since they load the libraries of the plugins of the app that the file of `--plugins` names.
class AppPlugins final {
  public:
    struct Entry {
        std::string_view id;
        HaylenPluginEntry entry = nullptr;
        PluginDefinition::Scope scope = PluginDefinition::Scope::Engine;

        // The services of the process that the `choose` of the section `engine` of `haylen.json` gives a plugin of the process.
        std::span<const std::string_view> chooses{};

        // The JSON object of the values of the parameters of the plugin over the defaults of its `plugin.json`, with the secrets that it ships, which the plugin reads through `haylen.core.PluginParameters`.
        std::string_view parameters = "{}";
    };

    // An optional built-in plugin of the engine, such as `haylen.physics3d`, which makes it with `createBuiltIn`.
    struct BuiltIn {
        std::string_view id;
        std::unique_ptr<Plugin> (*create)() = nullptr;
    };

    // Defined by the executable, not by the engine.
    [[nodiscard]] static std::span<const BuiltIn> getBuiltIns();

    // Defined by the executable, not by the engine.
    [[nodiscard]] static std::span<const Entry> getEntries();

    template <typename T> [[nodiscard]] static std::unique_ptr<Plugin> createBuiltIn() {
        return std::make_unique<T>();
    }
};

} // namespace haylen::core
