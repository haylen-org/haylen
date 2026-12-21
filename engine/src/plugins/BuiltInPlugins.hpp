#pragma once

#include "haylen/audio/Mixer.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/PluginSet.hpp"

namespace haylen::plugins {

// The plugins every engine starts with, which run an app without knowing which language it is written in.
class BuiltInPlugins final {
  public:
    // Adds them in dependency order, so each one starts after the plugins it uses, with what they need to know about the platform from the setup that the player hands the engine.
    static void addAll(core::PluginSet& set, const core::Engine::Setup& setup);

  private:
    [[nodiscard]] static audio::Mixer::Setup getAudioSetup(const core::Engine::Setup& setup);
};

} // namespace haylen::plugins
