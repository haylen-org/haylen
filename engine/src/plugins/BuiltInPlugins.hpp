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
    // Adds them in dependency order, so each one starts after the plugins it uses, with what they need to know about the platform from the setup that the player hands the engine, and each optional plugin that the program links at its place among them, one that is off by default only when `added` names it. Throws `std::logic_error` for a linked plugin that is no optional plugin of the engine.
    static void addAll(core::PluginSet& set, const core::Engine::Setup& setup, std::span<const core::AppPlugins::BuiltIn> linked, std::span<const std::string> added);

    // Checks the plugins that the `engine.add` of `haylen.json` names against the set that holds every plugin of the app. Throws `std::invalid_argument` for one that is not off by default and for one that the program does not link.
    static void checkAdded(const core::PluginSet& set, std::span<const std::string> added);

    [[nodiscard]] static bool isOptional(std::string_view id) noexcept;

    // Returns the plugins that a removal takes out: the ones it names and the optional plugins that build on any of them, such as `haylen.physics2d.box2d` with `haylen.physics2d`.
    [[nodiscard]] static std::vector<std::string> withDependents(std::span<const std::string> removed);

    // Returns the removal among those of an app that takes a plugin out, which is the plugin itself or one that it builds on, such as `haylen.gltf` for `haylen.graphics3d`, or an empty name when none does.
    [[nodiscard]] static std::string findRemoval(std::span<const std::string> removed, std::string_view id);

  private:
    // A built-in plugin that a program of an app may leave out, with the optional plugins that it does not run without, and whether it stays off until the app adds it.
    struct Optional {
        std::string_view id;
        std::array<std::string_view, 3> needs{};
        bool offByDefault = false;
    };

    // The built-in plugins that a program of an app may leave out, each with the static library of its own that the CMake option `HAYLEN_PLUGIN_<ID>` builds, which the generated project of an app links only while the `engine` section of its `haylen.json` keeps the plugin, or adds one that is off by default.
    static const std::array<Optional, 21> kOptional;

    [[nodiscard]] static bool isOffByDefault(std::string_view id) noexcept;
    static void addLinked(core::PluginSet& set, std::span<const core::AppPlugins::BuiltIn> linked, std::string_view id);
    [[nodiscard]] static audio::Mixer::Setup getAudioSetup(const core::PluginSet& set, const core::Engine::Setup& setup);
};

} // namespace haylen::plugins
