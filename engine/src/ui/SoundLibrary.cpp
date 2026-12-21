#include "ui/SoundLibrary.hpp"

#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "audio/SoundData.hpp"
#include "haylen/assets/Manager.hpp"

namespace haylen::ui {

SoundLibrary::SoundLibrary(assets::Manager& assetManager, audio::Mixer& audioMixer) : assets(assetManager), mixer(audioMixer) {}

void SoundLibrary::load(std::string_view path) {
    find(path);
}

void SoundLibrary::load(const Theme& theme) {
    for (std::size_t index = 0; index < Theme::kSoundCount; ++index) {
        if (const Theme::Cue* cue = theme.getSound(static_cast<Theme::Sound>(index))) {
            load(cue->sound);
        }
    }
}

void SoundLibrary::play(Theme::Sound role, const Theme::Cue& cue, double now) {
    const File& file = find(cue.sound);
    if (!file.error.empty()) {
        throw std::runtime_error("The UI sound \"" + cue.sound + "\" could not be loaded. " + file.error);
    }

    Channel& channel = channels[static_cast<std::size_t>(role)];
    if (!file.sound.isValid() || (channel.time && now - *channel.time < cue.interval)) {
        return;
    }

    // A theme names its bus, which the app may create after the theme loads.
    const std::optional<audio::Mixer::BusId> bus = mixer.findBus(cue.bus);
    if (!bus) {
        throw std::invalid_argument("The UI sound \"" + cue.sound + "\" plays through the audio bus \"" + cue.bus + "\", which does not exist. Create it with \"audio.createBus\" first.");
    }

    mixer.stop(channel.voice, kCutSeconds);
    channel.voice = mixer.play(file.sound, {.bus = *bus, .volume = cue.volume});
    channel.time = now;
}

void SoundLibrary::reload(std::string_view path) {
    if (const auto found = files.find(path); found != files.end()) {
        request(found->first);
    }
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
    file.loading = assets.loadAsync<std::shared_ptr<audio::SoundData>>("sound", path);
    // clang-format off
    file.loading->onDone([this, path](const assets::Handle<std::shared_ptr<audio::SoundData>>& loaded) {
        File& done = files.at(path);
        const assets::LoadError* failure = loaded.getError();
        done.error = failure != nullptr ? failure->what() : std::string();
        if (failure == nullptr) {
            done.sound = audio::Sound(loaded.get());
        }
    }, lifetime.getLifetime());
    // clang-format on
}

} // namespace haylen::ui
