#pragma once

#include <memory>

#include "haylen/audio/Effect.hpp"
#include "haylen/audio/EffectClient.hpp"

namespace haylen::audio {

// An effect of the engine as an object of the contract, which the calls of `haylen.audio.Mixer` take, such as `addEffect` and `removeEffect`. It lets go of the lent object once it goes, unless a call that keeps the effect took it, and a mixer of the engine takes the effect behind it back as it is.
class EffectObject final {
  public:
    EffectObject() = default;

    // Lends the effect, and throws `std::invalid_argument` for a missing effect.
    explicit EffectObject(std::shared_ptr<Effect> effect);
    ~EffectObject();

    EffectObject(EffectObject&& other) noexcept;
    EffectObject& operator=(EffectObject&& other) noexcept;
    EffectObject(const EffectObject&) = delete;
    EffectObject& operator=(const EffectObject&) = delete;

    [[nodiscard]] const EffectClient& getClient() const noexcept {
        return client;
    }

    // Hands the lent object to a call that releases it, such as `addEffect` of the mixer, so this object lets go of nothing.
    [[nodiscard]] EffectClient take() noexcept;

    // Returns the effect of the engine behind an object of the contract, or null for an effect of another implementation, such as the effect of a plugin.
    [[nodiscard]] static std::shared_ptr<Effect> find(const EffectClient& effect) noexcept;

  private:
    EffectClient client;
};

} // namespace haylen::audio
