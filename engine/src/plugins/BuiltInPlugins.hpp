#pragma once

#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/audio/Mixer.hpp"
#include "haylen/core/AppPlugins.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/PluginSet.hpp"

namespace haylen::plugins {

// The plugins every engine starts with, which run an app without knowing which language it is written in.
class BuiltInPlugins final {
  public:
    // Adds them in dependency order, so each one starts after the plugins it uses, with what they need to know about the platform from the setup that the player hands the engine, and each optional plugin that the program links at its place among them. Throws `std::logic_error` for a linked plugin that is no optional plugin of the engine.
    static void addAll(core::PluginSet& set, const core::Engine::Setup& setup, std::span<const core::AppPlugins::BuiltIn> linked);

    [[nodiscard]] static bool isOptional(std::string_view id) noexcept;

    // Returns the plugins that a removal takes out: the ones it names and the optional plugins that build on any of them, such as `haylen.physics2d.box2d` with `haylen.physics2d`.
    [[nodiscard]] static std::vector<std::string> withDependents(std::span<const std::string> removed);

  private:
    // A built-in plugin that a program of an app may leave out, with the optional plugins whose code it builds on.
    struct Optional {
        std::string_view id;
        std::array<std::string_view, 2> needs{};
    };

    // The built-in plugins that a program of an app may leave out, each with the static library of its own that the CMake option `HAYLEN_PLUGIN_<ID>` builds, which the generated project of an app links only while the `engine` section of its `haylen.json` keeps the plugin.
    static const std::array<Optional, 12> kOptional;

    static void addLinked(core::PluginSet& set, std::span<const core::AppPlugins::BuiltIn> linked, std::string_view id);
    [[nodiscard]] static audio::Mixer::Setup getAudioSetup(const core::Engine::Setup& setup);
};

} // namespace haylen::plugins
