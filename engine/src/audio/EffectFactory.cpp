#include "haylen/audio/EffectFactory.hpp"

#include <optional>
#include <stdexcept>
#include <string>

#include "haylen/audio/Analyzer.hpp"
#include "haylen/audio/Bitcrusher.hpp"
#include "haylen/audio/Chorus.hpp"
#include "haylen/audio/Compressor.hpp"
#include "haylen/audio/Delay.hpp"
#include "haylen/audio/EarlyReflections.hpp"
#include "haylen/audio/Flanger.hpp"
#include "haylen/audio/Gain.hpp"
#include "haylen/audio/Limiter.hpp"
#include "haylen/audio/PitchShift.hpp"
#include "haylen/audio/Reverb.hpp"
#include "haylen/core/TypeRegistry.hpp"

namespace haylen::audio {

EffectFactory::Kind EffectFactory::readKind(std::string_view name) {
    if (const std::optional<Kind> kind = core::EnumNames<Kind>::fromName(name)) {
        return *kind;
    }

    throw std::invalid_argument("The audio effect must be \"lowpass\", \"highpass\", \"bandpass\", \"notch\", \"allpass\", \"peak\", \"lowShelf\", \"highShelf\", \"delay\", \"reverb\", \"earlyReflections\", \"limiter\", \"analyzer\", \"compressor\", \"distortion\", \"chorus\", \"flanger\", \"gain\", \"pitchShift\" or \"bitcrusher\", not \"" + std::string(name) + "\".");
}

std::shared_ptr<Effect> EffectFactory::create(Kind kind, Options& options) {
    switch (kind) {
    case Kind::Lowpass:
        return createFilter(FilterEffect::Kind::Lowpass, options);
    case Kind::Highpass:
        return createFilter(FilterEffect::Kind::Highpass, options);
    case Kind::Bandpass:
        return createFilter(FilterEffect::Kind::Bandpass, options);
    case Kind::Notch:
        return createFilter(FilterEffect::Kind::Notch, options);
    case Kind::Allpass:
        return createFilter(FilterEffect::Kind::Allpass, options);
    case Kind::Peak:
        return createFilter(FilterEffect::Kind::Peak, options);
    case Kind::LowShelf:
        return createFilter(FilterEffect::Kind::LowShelf, options);
    case Kind::HighShelf:
        return createFilter(FilterEffect::Kind::HighShelf, options);
    case Kind::Delay:
        return createDelay(options);
    case Kind::Reverb:
        return createReverb(options);
    case Kind::EarlyReflections:
        return createEarlyReflections(options);
    case Kind::Limiter:
        return createLimiter(options);
    case Kind::Analyzer:
        return createAnalyzer(options);
    case Kind::Compressor:
        return createCompressor(options);
    case Kind::Distortion:
        return createDistortion(options);
    case Kind::Chorus:
        return createChorus(options);
    case Kind::Flanger:
        return createFlanger(options);
    case Kind::Gain:
        return createGain(options);
    case Kind::PitchShift:
        return createPitchShift(options);
    case Kind::Bitcrusher:
        return createBitcrusher(options);
    }

    throw std::invalid_argument("The kind of the audio effect is unknown.");
}

void EffectFactory::addTypes(core::TypeRegistry& types) {
    types.add<Effect>();
    types.add<FilterEffect>();
    types.add<Delay>();
    types.add<Reverb>();
    types.add<EarlyReflections>();
    types.add<Limiter>();
    types.add<Analyzer>();
    types.add<Compressor>();
    types.add<Distortion>();
    types.add<Chorus>();
    types.add<Flanger>();
    types.add<Gain>();
    types.add<PitchShift>();
    types.add<Bitcrusher>();
}

std::shared_ptr<Effect> EffectFactory::createFilter(FilterEffect::Kind kind, Options& options) {
    const bool gain = kind == FilterEffect::Kind::Peak || kind == FilterEffect::Kind::LowShelf || kind == FilterEffect::Kind::HighShelf;
    options.require(gain ? std::span<const std::string_view>(kGainFilterOptions) : std::span<const std::string_view>(kFilterOptions));

    FilterEffect::Settings settings;
    options.read("cutoff", settings.cutoff);
    options.read("q", settings.q);
    if (gain) {
        options.read("gain", settings.gain);
    }

    return std::make_shared<FilterEffect>(kind, settings);
}

std::shared_ptr<Effect> EffectFactory::createDelay(Options& options) {
    options.require(kDelayOptions);

    Delay::Settings settings;
    options.read("time", settings.time);
    options.read("maxTime", settings.maxTime);
    options.read("feedback", settings.feedback);
    options.read("wet", settings.wet);
    options.read("dry", settings.dry);
    return std::make_shared<Delay>(settings);
}

std::shared_ptr<Effect> EffectFactory::createReverb(Options& options) {
    options.require(kReverbOptions);

    Reverb::Settings settings;
    options.read("roomSize", settings.roomSize);
    options.read("damping", settings.damping);
    options.read("width", settings.width);
    options.read("wet", settings.wet);
    options.read("dry", settings.dry);
    return std::make_shared<Reverb>(settings);
}

std::shared_ptr<Effect> EffectFactory::createEarlyReflections(Options& options) {
    options.require(kEarlyReflectionsOptions);

    EarlyReflections::Settings settings;
    options.read("roomSize", settings.roomSize);
    options.read("damping", settings.damping);
    options.read("wet", settings.wet);
    options.read("dry", settings.dry);
    return std::make_shared<EarlyReflections>(settings);
}

std::shared_ptr<Effect> EffectFactory::createLimiter(Options& options) {
    options.require(kLimiterOptions);

    Limiter::Settings settings;
    options.read("threshold", settings.threshold);
    options.read("release", settings.release);
    return std::make_shared<Limiter>(settings);
}

std::shared_ptr<Effect> EffectFactory::createAnalyzer(Options& options) {
    options.require(kAnalyzerOptions);

    Analyzer::Settings settings;
    options.read("size", settings.size);
    options.read("smoothing", settings.smoothing);
    options.read("minDecibels", settings.minDecibels);
    options.read("maxDecibels", settings.maxDecibels);
    return std::make_shared<Analyzer>(settings);
}

std::shared_ptr<Effect> EffectFactory::createCompressor(Options& options) {
    options.require(kCompressorOptions);

    Compressor::Settings settings;
    options.read("threshold", settings.threshold);
    options.read("ratio", settings.ratio);
    options.read("knee", settings.knee);
    options.read("attack", settings.attack);
    options.read("release", settings.release);
    options.read("makeup", settings.makeup);
    return std::make_shared<Compressor>(settings);
}

std::shared_ptr<Effect> EffectFactory::createDistortion(Options& options) {
    options.require(kDistortionOptions);

    Distortion::Settings settings;
    options.read("shape", settings.shape);
    options.read("drive", settings.drive);
    options.read("wet", settings.wet);
    options.read("dry", settings.dry);
    return std::make_shared<Distortion>(settings);
}

std::shared_ptr<Effect> EffectFactory::createChorus(Options& options) {
    options.require(kChorusOptions);

    Chorus::Settings settings;
    options.read("rate", settings.rate);
    options.read("depth", settings.depth);
    options.read("delay", settings.delay);
    options.read("wet", settings.wet);
    options.read("dry", settings.dry);
    return std::make_shared<Chorus>(settings);
}

std::shared_ptr<Effect> EffectFactory::createFlanger(Options& options) {
    options.require(kFlangerOptions);

    Flanger::Settings settings;
    options.read("rate", settings.rate);
    options.read("depth", settings.depth);
    options.read("delay", settings.delay);
    options.read("feedback", settings.feedback);
    options.read("wet", settings.wet);
    options.read("dry", settings.dry);
    return std::make_shared<Flanger>(settings);
}

std::shared_ptr<Effect> EffectFactory::createGain(Options& options) {
    options.require(kGainOptions);

    Gain::Settings settings;
    options.read("volume", settings.volume);
    options.read("pan", settings.pan);
    return std::make_shared<Gain>(settings);
}

std::shared_ptr<Effect> EffectFactory::createPitchShift(Options& options) {
    options.require(kPitchShiftOptions);

    PitchShift::Settings settings;
    options.read("semitones", settings.semitones);
    options.read("window", settings.window);
    options.read("wet", settings.wet);
    options.read("dry", settings.dry);
    return std::make_shared<PitchShift>(settings);
}

std::shared_ptr<Effect> EffectFactory::createBitcrusher(Options& options) {
    options.require(kBitcrusherOptions);

    Bitcrusher::Settings settings;
    options.read("bits", settings.bits);
    options.read("downsample", settings.downsample);
    options.read("wet", settings.wet);
    options.read("dry", settings.dry);
    return std::make_shared<Bitcrusher>(settings);
}

} // namespace haylen::audio
