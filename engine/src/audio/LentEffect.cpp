#include "audio/LentEffect.hpp"

#include <algorithm>
#include <utility>

#include "haylen/core/ContractError.hpp"

namespace haylen::audio {

LentEffect::LentEffect(std::shared_ptr<Effect> lent) noexcept : effect(std::move(lent)) {}

// The receiver owns the lent object from here on and ends it with `release`.
EffectClient LentEffect::lend(std::shared_ptr<Effect> effect) {
    auto* lent = new LentEffect(std::move(effect));
    return lent->getClient();
}

std::shared_ptr<Effect> LentEffect::find(EffectClient effect) noexcept {
    const auto* lent = dynamic_cast<const LentEffect*>(EffectProvider::findProvider(effect.getObject()));
    return lent != nullptr ? lent->effect : nullptr;
}

// The output takes the largest block now, so processing never allocates.
void LentEffect::prepare(const EffectClient::Format& format) {
    if (format.sampleRate == 0 || format.channels == 0 || format.maxFrames == 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "An effect needs a format with a sample rate, channels and a largest block.");
    }

    effect->prepare(format.sampleRate, format.channels);
    output.assign(static_cast<std::size_t>(format.maxFrames) * format.channels, 0.0F);
    channels = format.channels;
    maxFrames = format.maxFrames;
}

std::span<const std::byte> LentEffect::process(std::span<const std::byte> input, std::uint32_t frames) noexcept {
    const std::size_t inputFrames = channels > 0 ? input.size() / (sizeof(float) * channels) : 0;
    const auto count = static_cast<std::uint32_t>(std::min<std::size_t>({frames, maxFrames, inputFrames}));
    effect->process(reinterpret_cast<const float*>(input.data()), output.data(), count);
    return std::as_bytes(std::span<const float>(output.data(), static_cast<std::size_t>(count) * channels));
}

float LentEffect::getTail() noexcept {
    return effect->getTail();
}

void LentEffect::release() noexcept {
    delete this;
}

} // namespace haylen::audio
