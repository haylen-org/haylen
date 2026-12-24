#pragma once

#include <array>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/assets/Handle.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/audio/SoundObject.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Theme.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::audio {
class SoundData;
}

namespace haylen::core {
class JobSystem;
}

namespace haylen::ui {

// Loads the sounds that themes and styles give the interactions of the UI once, in the background, and plays them through the mixer on the frame thread. Each interaction plays one voice at a time: a play fades out the voice of the last play of its interaction, and a play sooner than the interval of its cue after that last play plays nothing, so a held key that moves the focus fast plays a steady row of ticks that never piles up. It also loads the sound files that views play, measures their waveforms on the task pool and plays their voices until the node that plays one ends. The interactions of an app without a mixer play nothing, and a view that plays a sound there fails with the plugin that the app leaves out.
class SoundLibrary final {
  public:
    // How long the voice of the last play of an interaction fades out when the next play cuts it, so the cut never clicks.
    static constexpr float kCutSeconds = 0.01F;

    // The columns of the waveform of a sound of a view, enough for a view as wide as a screen.
    static constexpr std::size_t kWaveformColumns = 4096;

    SoundLibrary(assets::Manager& assetManager, audio::MixerClient audioMixer, core::JobSystem& jobSystem);
    ~SoundLibrary();

    SoundLibrary(const SoundLibrary&) = delete;
    SoundLibrary& operator=(const SoundLibrary&) = delete;

    // Starts loading a sound file of the package `content/` folder in the background, unless it is loading or loaded already.
    void load(std::string_view path);
    void load(const Theme& theme);

    // Plays the cue of an interaction at the app time `now` in seconds. A sound that is still loading plays nothing. Throws once the sound failed to load, and for a bus that the mixer does not have.
    void play(Theme::Sound role, const Theme::Cue& cue, double now);

    // Loads a sound read from a changed file again, and keeps playing the sound it had until the new one arrives, which a view measures again.
    void reload(std::string_view path);

    // Returns the sound file of a view with its waveform, which starts measuring once the sound loaded.
    [[nodiscard]] const Context::SoundFile& findView(std::string_view path);

    // Plays the voice of a view, which stops once its owner ends or the library goes.
    HaylenHandle playView(const audio::Sound& sound, const audio::MixerClient::PlayOptions& options, const core::Lifetime& owner);

    [[nodiscard]] audio::MixerClient getMixer() const noexcept {
        return mixer;
    }

  private:
    // The sound of a file with its waveform, the sound as an object of the mixer, which the plays of the cues share, the load that brings it, which a reload replaces, and whether its waveform measures.
    struct File {
        Context::SoundFile view;
        audio::SoundObject object;
        std::optional<assets::Handle<std::shared_ptr<audio::SoundData>>> loading;
        bool measuring = false;
    };

    struct Channel {
        HaylenHandle voice{};
        std::optional<double> time;
    };

    // Returns the file of a path, which starts loading when it is new.
    File& find(std::string_view path);
    void request(const std::string& path);
    void measure(const std::string& path, const audio::Sound& sound);

    assets::Manager& assets;
    audio::MixerClient mixer;
    core::JobSystem& jobs;
    std::map<std::string, File, std::less<>> files;
    std::array<Channel, Theme::kSoundCount> channels{};

    // The voices of views with the actions that stop them when their nodes end.
    std::map<HaylenHandle, core::ScopedConnection> viewVoices;

    // Loads that finish after the library is gone drop their result.
    core::LifetimeSource lifetime;
};

} // namespace haylen::ui
