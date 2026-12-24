#include "ui/SoundLibrary.hpp"

#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "audio/SoundData.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/MixerValues.hpp"
#include "haylen/audio/Waveform.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::ui {

SoundLibrary::SoundLibrary(assets::Manager& assetManager, audio::MixerClient audioMixer, core::JobSystem& jobSystem) : assets(assetManager), mixer(audioMixer), jobs(jobSystem) {}

// The voices of views go with the UI, since no node of a view that stays can play them any more.
SoundLibrary::~SoundLibrary() {
    for (const auto& [voice, ending] : viewVoices) {
        mixer.stop(voice, kCutSeconds);
    }
}

void SoundLibrary::load(std::string_view path) {
    if (mixer.isPresent()) {
        find(path);
    }
}

void SoundLibrary::load(const Theme& theme) {
    for (std::size_t index = 0; index < Theme::kSoundCount; ++index) {
        if (const Theme::Cue* cue = theme.getSound(static_cast<Theme::Sound>(index))) {
            load(cue->sound);
        }
    }
}

void SoundLibrary::play(Theme::Sound role, const Theme::Cue& cue, double now) {
    if (!mixer.isPresent()) {
        return;
    }

    const File& file = find(cue.sound);
    if (!file.view.error.empty()) {
        throw std::runtime_error("The UI sound \"" + cue.sound + "\" could not be loaded. " + file.view.error);
    }

    Channel& channel = channels[static_cast<std::size_t>(role)];
    if (!file.view.sound.isValid() || (channel.time && now - *channel.time < cue.interval)) {
        return;
    }

    // A theme names its bus, which the app may create after the theme loads.
    const std::optional<HaylenHandle> bus = audio::MixerValues::findBus(mixer, cue.bus);
    if (!bus) {
        throw std::invalid_argument("The UI sound \"" + cue.sound + "\" plays through the audio bus \"" + cue.bus + "\", which does not exist. Add it with \"audio.addBus\" first.");
    }

    audio::MixerClient::PlayOptions options = audio::MixerValues::makePlayOptions(*bus);
    options.volume = cue.volume;
    if (channel.voice != 0) {
        mixer.stop(channel.voice, kCutSeconds);
    }

    channel.voice = mixer.play(file.object.getClient(), options);
    channel.time = now;
}

void SoundLibrary::reload(std::string_view path) {
    if (const auto found = files.find(path); found != files.end()) {
        request(found->first);
    }
}

const Context::SoundFile& SoundLibrary::findView(std::string_view path) {
    File& file = find(path);
    if (file.view.sound.isValid() && !file.view.waveform && !file.measuring && file.view.error.empty()) {
        measure(std::string(path), file.view.sound);
    }

    return file.view;
}

// The voices of views that ended leave the list as a new one joins, so the list holds only the voices that may still play.
HaylenHandle SoundLibrary::playView(const audio::Sound& sound, const audio::MixerClient::PlayOptions& options, const core::Lifetime& owner) {
    std::erase_if(viewVoices, [this](const auto& entry) { return !mixer.isActive(entry.first); });
    const audio::SoundObject played(sound);
    const HaylenHandle voice = mixer.play(played.getClient(), options);
    viewVoices.emplace(voice, core::ScopedConnection(owner.onEnd([this, voice] { mixer.stop(voice, kCutSeconds); })));
    return voice;
}

SoundLibrary::File& SoundLibrary::find(std::string_view path) {
    if (const auto found = files.find(path); found != files.end()) {
        return found->second;
    }

    const auto added = files.emplace(std::string(path), File{}).first;
    request(added->first);
    return added->second;
}

// A load that fails keeps its error, which every play of the sound reports, until a reload brings the sound.
void SoundLibrary::request(const std::string& path) {
    File& file = files.at(path);
    if (!mixer.isPresent()) {
        file.view.error = "The app leaves out the plugin \"haylen.audio\", which plays the sounds. Take it out of the \"engine.remove\" list of \"haylen.json\".";
        return;
    }

    file.loading = assets.loadAsync<std::shared_ptr<audio::SoundData>>("sound", path);
    // clang-format off
    file.loading->onDone([this, path](const assets::Handle<std::shared_ptr<audio::SoundData>>& loaded) {
        File& done = files.at(path);
        const assets::LoadError* failure = loaded.getError();
        done.view.error = failure != nullptr ? failure->what() : std::string();
        if (failure == nullptr) {
            done.view.sound = audio::Sound(loaded.get());
            done.object = audio::SoundObject(done.view.sound);
            done.view.waveform.reset();
            done.measuring = false;
        }
    }, lifetime.getLifetime());
    // clang-format on
}

// A waveform that arrives after a reload brought another sound measured the sound before it, so it drops, and the next view that asks measures the new one.
void SoundLibrary::measure(const std::string& path, const audio::Sound& sound) {
    files.at(path).measuring = true;
    // clang-format off
    jobs.run([sound] { return std::make_shared<const audio::Waveform>(audio::Waveform::measure(sound, kWaveformColumns)); }, [this, path, sound](core::Result<std::shared_ptr<const audio::Waveform>> result) {
        File& file = files.at(path);
        if (!(file.view.sound == sound)) {
            return;
        }

        file.measuring = false;
        if (!result.isOk()) {
            file.view.error = "Its waveform could not be measured. " + result.getFailure().message;
            return;
        }

        file.view.waveform = std::move(result).getValue();
    }, {.owner = lifetime.getLifetime()});
    // clang-format on
}

} // namespace haylen::ui
