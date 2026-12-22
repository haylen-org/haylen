#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::audio {

// The built-in plugin `haylen.audio.vorbis`, which adds the decoder of Ogg Vorbis files, built on stb_vorbis, to the decoders of the audio plugin as it starts, with the extensions that the `sound` asset type loads. An app that removes this plugin in the `engine` section of `haylen.json` leaves the decoder out of its binary.
class VorbisPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;

  private:
    HaylenObject decodersObject{};
};

} // namespace haylen::audio
