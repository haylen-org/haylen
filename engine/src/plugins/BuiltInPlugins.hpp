#pragma once

#include <array>
#include <span>
#include <string>
#include <string_view>

#include "haylen/audio/Mixer.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/PluginSet.hpp"

namespace haylen::plugins {

// The plugins every engine starts with, which run an app without knowing which language it is written in.
class BuiltInPlugins final {
  public:
    // Adds them in dependency order, so each one starts after the plugins it uses, with what they need to know about the platform from the setup that the player hands the engine.
    static void addAll(core::PluginSet& set, const core::Engine::Setup& setup);

    // The modules of the engine that the `modules` list of `haylen.json` names, each the built-in plugin `haylen.<module>`, which an app leaves out by leaving its name out of the list.
    static constexpr std::array<std::string_view, 10> kModules{"animation2d", "particles2d", "physics2d", "navigation2d", "tiled", "graphics3d", "gltf", "animation3d", "navigation3d", "physics3d"};

    // Removes from the set the plugin of every module that the list leaves out. Throws `std::invalid_argument` for a name that is no module of the engine.
    static void keepModules(core::PluginSet& set, std::span<const std::string> modules);

  private:
    [[nodiscard]] static audio::Mixer::Setup getAudioSetup(const core::Engine::Setup& setup);
};

} // namespace haylen::plugins
