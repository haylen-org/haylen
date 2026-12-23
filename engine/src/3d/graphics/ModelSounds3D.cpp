#include "haylen/3d/graphics/ModelSounds3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "audio/SoundGraphSet.hpp"
#include "audio/SoundGraphState.hpp"
#include "haylen/audio/MixerValues.hpp"

namespace haylen::graphics3d {

ModelSounds3D::ModelSounds3D(std::shared_ptr<const ModelData3D::Sounds> value, audio::MixerClient sound) : model(std::move(value)), state(std::make_shared<audio::SoundGraphState>(model->set)), mixer(sound) {
    if (mixer.isPresent()) {
        busHandle = audio::MixerValues::findBus(mixer, bus).value_or(HaylenHandle{});
    }
}

std::vector<std::string> ModelSounds3D::getSources() const {
    std::vector<std::string> names;
    for (const ModelData3D::Sounds::Source& source : model->sources) {
        names.push_back(source.name);
    }

    return names;
}

void ModelSounds3D::play(std::string_view source) {
    state->play(findSource(source));
}

void ModelSounds3D::pause(std::string_view source) {
    state->pause(findSource(source));
}

void ModelSounds3D::stop(std::string_view source) {
    state->stop(findSource(source));
}

ModelSounds3D::State ModelSounds3D::getState(std::string_view source) const {
    switch (state->getSource(findSource(source)).status) {
    case audio::SoundGraphState::Status::Playing:
        return State::Playing;
    case audio::SoundGraphState::Status::Paused:
        return State::Paused;
    case audio::SoundGraphState::Status::Finished:
        return State::Finished;
    default:
        return State::Stopped;
    }
}

float ModelSounds3D::getGain(std::string_view source) const {
    return state->getSource(findSource(source)).playback.gain;
}

void ModelSounds3D::setGain(std::string_view source, float value) {
    const std::size_t index = findSource(source);
    if (!std::isfinite(value) || value < 0.0F) {
        throw std::invalid_argument("The gain of a source of a model must be a finite number of at least 0.");
    }

    audio::SoundGraphSet::Playback playback = state->getSource(index).playback;
    playback.gain = value;
    state->setPlayback(index, playback);
}

void ModelSounds3D::setVolume(float value) {
    if (!std::isfinite(value) || value < 0.0F) {
        throw std::invalid_argument("The volume of the sounds of a model must be a finite number of at least 0.");
    }

    volume = value;
}

void ModelSounds3D::setBus(std::string_view name) {
    if (mixer.isPresent()) {
        const std::optional<HaylenHandle> found = audio::MixerValues::findBus(mixer, name);
        if (!found) {
            throw std::invalid_argument(std::format("The audio bus \"{}\" of the sounds of a model does not exist. Add the bus first or name another one.", name));
        }

        busHandle = *found;
    }

    bus = name;
}

std::size_t ModelSounds3D::findSource(std::string_view name) const {
    const auto found = std::ranges::find(model->sources, name, &ModelData3D::Sounds::Source::name);
    if (found == model->sources.end()) {
        throw std::invalid_argument(std::format("The model has no audio source \"{}\". Pick one of the names of its \"sources\".", name));
    }

    return static_cast<std::size_t>(found - model->sources.begin());
}

void ModelSounds3D::take(std::shared_ptr<const ModelData3D::Sounds> value) {
    using Status = audio::SoundGraphState::Status;
    const std::shared_ptr<const ModelData3D::Sounds> before = std::exchange(model, std::move(value));
    const std::shared_ptr<audio::SoundGraphState> held = std::exchange(state, std::make_shared<audio::SoundGraphState>(model->set));
    for (std::size_t index = 0; index < model->sources.size(); ++index) {
        const auto same = std::ranges::find(before->sources, model->sources[index].name, &ModelData3D::Sounds::Source::name);
        if (same == before->sources.end()) {
            continue;
        }

        const Status status = held->getSource(static_cast<std::size_t>(same - before->sources.begin())).status;
        state->stop(index);
        if (status == Status::Playing || status == Status::Paused) {
            state->play(index);
        }

        if (status == Status::Paused) {
            state->pause(index);
        }
    }
}

} // namespace haylen::graphics3d
