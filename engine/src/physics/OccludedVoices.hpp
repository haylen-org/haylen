#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/SpatializerClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics {

// The voices that a sound occlusion of a world of either dimension follows, with the share of the rays of each one that bodies block, which it smooths and hands the mixer. The occlusion of the dimension casts the rays.
class OccludedVoices final {
  public:
    // Takes the mixer and the space that the voices of the dimension live in.
    OccludedVoices(audio::MixerClient sounds, audio::SpatializerClient::Space lives) noexcept : mixer(sounds), space(lives) {}

    // Checks the numbers of the options of an occlusion. Throws `std::invalid_argument` with a sentence that names the option, the dimension and its unit of length.
    static void check(std::string_view dimension, std::string_view unit, float direct, float reverb, float spread, float smoothing) {
        if (!(direct >= 0.0F && direct <= 1.0F) || !(reverb >= 0.0F && reverb <= 1.0F)) {
            throw std::invalid_argument(std::format("A {} sound occlusion needs a \"direct\" and a \"reverb\" from 0 to 1.", dimension));
        }

        if (!std::isfinite(spread) || spread < 0.0F) {
            throw std::invalid_argument(std::format("A {} sound occlusion needs a \"spread\" of 0 {} or more.", dimension, unit));
        }

        if (!std::isfinite(smoothing) || smoothing < 0.0F) {
            throw std::invalid_argument(std::format("A {} sound occlusion needs a \"smoothing\" of 0 seconds or more.", dimension));
        }
    }

    // Tells whether a voice plays in the space of the dimension.
    [[nodiscard]] bool canFollow(HaylenHandle voice) const {
        return findEmitter(voice).has_value();
    }

    void add(HaylenHandle voice) {
        if (!has(voice)) {
            voices.push_back({.voice = voice});
        }
    }

    void remove(HaylenHandle voice) {
        const auto found = std::ranges::find(voices, voice, &Followed::voice);
        if (found == voices.end()) {
            return;
        }

        voices.erase(found);
        open(voice);
    }

    // Lets every voice sound open again and follows none.
    void clear() noexcept {
        for (const Followed& followed : voices) {
            open(followed.voice);
        }

        voices.clear();
    }

    [[nodiscard]] bool has(HaylenHandle voice) const noexcept {
        return std::ranges::find(voices, voice, &Followed::voice) != voices.end();
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return voices.size();
    }

    [[nodiscard]] float getBlocked(HaylenHandle voice) const noexcept {
        const auto found = std::ranges::find(voices, voice, &Followed::voice);
        return found != voices.end() ? found->blocked : 0.0F;
    }

    // Drops the voices that ended or left the space and returns where each of the others sounds from, in the order that `apply` names them by.
    [[nodiscard]] std::span<const math::Vec3> readPlaces() {
        places.clear();
        std::size_t kept = 0;
        for (std::size_t index = 0; index < voices.size(); ++index) {
            const std::optional<audio::SpatializerClient::Emitter> emitter = findEmitter(voices[index].voice);
            if (!emitter) {
                continue;
            }

            voices[kept] = voices[index];
            places.push_back(emitter->position);
            ++kept;
        }

        voices.resize(kept);
        return places;
    }

    // Returns the share of a change that a step of the time takes, so a change lasts about `smoothing` seconds at any step rate.
    [[nodiscard]] static float getFollow(float deltaSeconds, float smoothing) {
        return smoothing > 0.0F ? 1.0F - math::Math::exp(-deltaSeconds / smoothing) : 1.0F;
    }

    // Moves the blocked share of a voice toward the share of its rays that hit a body, and sets its occlusion.
    void apply(std::size_t index, float share, float follow, float direct, float reverb) {
        Followed& followed = voices[index];
        followed.blocked += (share - followed.blocked) * follow;
        mixer.setOcclusion(followed.voice, {.direct = followed.blocked * direct, .reverb = followed.blocked * reverb});
    }

  private:
    struct Followed {
        HaylenHandle voice{};
        float blocked = 0.0F;
    };

    // A voice that ended keeps no occlusion to clear.
    void open(HaylenHandle voice) noexcept {
        if (canFollow(voice)) {
            mixer.setOcclusion(voice, {});
        }
    }

    // A mixer answers `notFound` for the emitter of a voice that is not positional.
    [[nodiscard]] std::optional<audio::SpatializerClient::Emitter> findEmitter(HaylenHandle voice) const {
        if (!mixer.isActive(voice)) {
            return std::nullopt;
        }

        try {
            const audio::SpatializerClient::Emitter emitter = mixer.getEmitter(voice);
            return emitter.space == space ? std::optional(emitter) : std::nullopt;
        } catch (const core::ContractError& error) {
            if (error.getResult() != HAYLEN_RESULT_NOT_FOUND) {
                throw;
            }

            return std::nullopt;
        }
    }

    audio::MixerClient mixer;
    audio::SpatializerClient::Space space;
    std::vector<Followed> voices;
    std::vector<math::Vec3> places;
};

} // namespace haylen::physics
