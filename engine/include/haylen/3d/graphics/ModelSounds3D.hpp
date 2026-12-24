#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/EnumTable.hpp"

namespace haylen::audio {
class SoundGraphState;
}

namespace haylen::graphics3d {

// The sounds of `KHR_audio_emitter` and `KHR_audio_graph` that one copy of a model plays, which `Graphics3DPlugin::getSounds` returns: the sources of its file by the names that `ModelData3D::Sounds` gives them, with the volume and the bus of everything that the copy sounds. A change is heard within about 0.2 seconds, and one that comes after the copy left changes nothing that sounds.
class ModelSounds3D final {
  public:
    // What a source does, where one that came to its end by itself is finished.
    enum class State : std::uint8_t {
        Stopped,
        Playing,
        Paused,
        Finished,
    };

    // The bus that the copies play through unless the app names another one.
    static constexpr std::string_view kDefaultBus = "sfx";

    ModelSounds3D(std::shared_ptr<const ModelData3D::Sounds> value, audio::MixerClient sound);

    // The names of the sources in the order of the file.
    [[nodiscard]] std::vector<std::string> getSources() const;

    // Plays a source from its start, or lets it go on when it is paused, pauses one that plays and stops one, and tells what it does. Each throws `std::invalid_argument` for a source that the file lacks.
    void play(std::string_view source);
    void pause(std::string_view source);
    void stop(std::string_view source);
    [[nodiscard]] State getState(std::string_view source) const;

    // The gain of a source, which starts at the one of the file. Throws `std::invalid_argument` for a source that the file lacks and for a gain that is negative or not finite.
    [[nodiscard]] float getGain(std::string_view source) const;
    void setGain(std::string_view source, float value);

    // The volume of everything that the copy sounds, 1 at first. Throws `std::invalid_argument` for one that is negative or not finite.
    [[nodiscard]] float getVolume() const noexcept {
        return volume;
    }
    void setVolume(float value);

    // The bus of the mixer that the copy plays through. Throws `std::invalid_argument` for a name that the mixer lacks.
    [[nodiscard]] const std::string& getBus() const noexcept {
        return bus;
    }
    void setBus(std::string_view name);

  private:
    friend class ModelVoices3D;

    [[nodiscard]] std::size_t findSource(std::string_view name) const;
    [[nodiscard]] HaylenHandle findBus(std::string_view name) const;

    // Takes the sounds of a file that hot reload read again, whose sources go on as those of the same name did, from their start.
    void take(std::shared_ptr<const ModelData3D::Sounds> value);

    std::shared_ptr<const ModelData3D::Sounds> model;
    std::shared_ptr<audio::SoundGraphState> state;
    audio::MixerClient mixer;
    std::string bus{kDefaultBus};
    HaylenHandle busHandle{};
    float volume = 1.0F;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::ModelSounds3D::State> : EnumTable<haylen::graphics3d::ModelSounds3D::State> {
    static constexpr std::array<Entry, 4> kNames{{{"stopped", Value::Stopped}, {"playing", Value::Playing}, {"paused", Value::Paused}, {"finished", Value::Finished}}};
};

} // namespace haylen::core
