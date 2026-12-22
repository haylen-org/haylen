#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::audio {

// The built-in plugin `haylen.audio.miniaudio`, which adds the decoder of WAV, FLAC and MP3 files, built on miniaudio, to the decoders of the audio plugin as it starts, with the extensions that the `sound` asset type loads. An app that removes this plugin in the `engine` section of `haylen.json` leaves the decoder out of its binary.
class MiniaudioPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;

  private:
    HaylenObject decodersObject{};
};

} // namespace haylen::audio
