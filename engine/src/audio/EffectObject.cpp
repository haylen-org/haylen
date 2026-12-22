#include "haylen/audio/EffectObject.hpp"

#include <stdexcept>
#include <utility>

#include "audio/LentEffect.hpp"

namespace haylen::audio {

EffectObject::EffectObject(std::shared_ptr<Effect> effect) {
    if (effect == nullptr) {
        throw std::invalid_argument("A missing audio effect cannot reach a mixer.");
    }

    client = LentEffect::lend(std::move(effect));
}

EffectObject::~EffectObject() {
    if (client.isPresent()) {
        client.release();
    }
}

EffectObject::EffectObject(EffectObject&& other) noexcept : client(std::exchange(other.client, EffectClient())) {}

EffectObject& EffectObject::operator=(EffectObject&& other) noexcept {
    if (this != &other) {
        if (client.isPresent()) {
            client.release();
        }

        client = std::exchange(other.client, EffectClient());
    }

    return *this;
}

EffectClient EffectObject::take() noexcept {
    return std::exchange(client, EffectClient());
}

std::shared_ptr<Effect> EffectObject::find(const EffectClient& effect) noexcept {
    return LentEffect::find(effect);
}

} // namespace haylen::audio
