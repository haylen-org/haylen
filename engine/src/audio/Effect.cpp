#include "haylen/audio/Effect.hpp"

#include "audio/EffectNode.hpp"
#include "haylen/core/TypeBuilder.hpp"

namespace haylen::audio {

Effect::Effect() = default;

Effect::~Effect() = default;

void Effect::describe(core::TypeBuilder<Effect>& type) {
    type.name("Effect");
    type.property<&Effect::isAttached>("attached");
    type.property<&Effect::getTail>("tail");
}

} // namespace haylen::audio
