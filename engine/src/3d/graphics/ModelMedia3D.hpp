#pragma once

#include "3d/graphics/ModelVideos3D.hpp"
#include "3d/graphics/ModelVoices3D.hpp"

namespace haylen::graphics3d {

// The videos and the sounds that the copies of models play, which the copies, the behavior graphs and the tracks of clips share.
struct ModelMedia3D {
    ModelMedia3D(core::Engine& engine, audio::MixerClient mixer) noexcept : videos(engine), voices(mixer) {}

    ModelVideos3D videos;
    ModelVoices3D voices;
};

} // namespace haylen::graphics3d
