#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/input/GestureRecognizer.hpp"

namespace haylen::input {

// Recognizes the taps, double taps, long presses, swipes and pinches of the engine and adds them to the recognizers of the input, as a plugin adds its own. An app that removes the plugin in the `engine` section of `haylen.json` lets a plugin recognize the gestures of those types in its place.
class GesturesPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;

  private:
    GestureRecognizer gestures;
    HaylenObject inputObject{};
};

} // namespace haylen::input
