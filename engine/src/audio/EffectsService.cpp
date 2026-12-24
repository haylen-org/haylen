#include "audio/EffectsService.hpp"

#include <format>
#include <string>
#include <typeinfo>
#include <utility>

#include "audio/LentEffect.hpp"
#include "core/VariantJson.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::audio {

EffectsService::Values::Values(core::JsonReader values) noexcept : reader(std::move(values)) {}

void EffectsService::Values::require(std::span<const std::string_view> names) {
    static_cast<void>(reader.requireObject(names));
}

void EffectsService::Values::read(const char* name, float& value) const {
    reader.readInto(name, value);
}

void EffectsService::Values::read(const char* name, std::uint32_t& value) const {
    reader.readInto(name, value);
}

void EffectsService::Values::read(const char* name, Distortion::Shape& value) const {
    reader.readInto(name, value);
}

void EffectsService::start(const core::TypeRegistry& registry, core::LifetimesService& owners) noexcept {
    types = &registry;
    lifetimes = &owners;
}

void EffectsService::stop() {
    effects.clear();
}

HaylenHandle EffectsService::create(HaylenOwner owner, const EffectsClient::Options& options) {
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    const core::Json given = options.values.isNil() ? core::Json::object() : core::VariantJson::toJson(options.values);
    // clang-format off
    std::shared_ptr<Effect> effect = core::ContractError::asInvalidResult([&] {
        Values values(core::JsonReader::fromSubject(given, std::format("options map of the audio effect \"{}\"", options.kind)));
        return EffectFactory::create(EffectFactory::readKind(options.kind), values);
    });
    // clang-format on
    return effects.add(std::move(effect), lifetime);
}

HaylenHandle EffectsService::fromObject(EffectClient effect, HaylenOwner owner) {
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    std::shared_ptr<Effect> found = LentEffect::find(effect);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The audio effect comes from a plugin, which alone knows its options. Hand over an effect of the engine.");
    }

    return effects.add(std::move(found), lifetime);
}

EffectClient EffectsService::share(HaylenHandle effect) {
    return LentEffect::lend(get(effect));
}

// The pointer is that of the class of the effect, which the accessors of its type read.
HaylenInstance EffectsService::getInstance(HaylenHandle effect) {
    Effect& held = *get(effect);
    return {.type = types->get(typeid(held)).getId(), .pointer = dynamic_cast<void*>(&held)};
}

std::uint64_t EffectsService::readFrequencies(HaylenHandle effect, varn_dataview* levels) {
    Analyzer& analyzer = getAnalyzer(effect);
    return core::ContractError::asInvalidResult([&] { return analyzer.readFrequencies(core::FloatBuffer(varn::dataview::DataView::share(levels)).getValues()); });
}

std::uint64_t EffectsService::readWaveform(HaylenHandle effect, varn_dataview* samples) {
    Analyzer& analyzer = getAnalyzer(effect);
    return core::ContractError::asInvalidResult([&] { return analyzer.readWaveform(core::FloatBuffer(varn::dataview::DataView::share(samples)).getValues()); });
}

void EffectsService::release(HaylenHandle effect) {
    effects.remove(effect, std::format("The audio effect {}", effect));
}

const std::shared_ptr<Effect>& EffectsService::get(HaylenHandle effect) const {
    const std::shared_ptr<Effect>* found = effects.find(effect);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The audio effect {} was released or its owner ended.", effect));
    }

    return *found;
}

Analyzer& EffectsService::getAnalyzer(HaylenHandle effect) const {
    auto* analyzer = dynamic_cast<Analyzer*>(get(effect).get());
    if (analyzer == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::format("The audio effect {} measures no sound. Make an effect of the kind \"analyzer\".", effect));
    }

    return *analyzer;
}

} // namespace haylen::audio
