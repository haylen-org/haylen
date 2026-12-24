#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/audio/Distortion.hpp"
#include "haylen/audio/Effect.hpp"
#include "haylen/audio/FilterEffect.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::core {
class TypeRegistry;
}

namespace haylen::audio {

// Makes the effects of the engine by the name of their kind, with the options that a caller gives by their names, such as the table of a script or the map of a plugin. Code that knows the class of its effect makes it with the constructor instead.
class EffectFactory final {
  public:
    // The kinds of effects, where each kind of `Filter` stands by itself.
    enum class Kind : std::uint8_t {
        Lowpass,
        Highpass,
        Bandpass,
        Notch,
        Allpass,
        Peak,
        LowShelf,
        HighShelf,
        Delay,
        Reverb,
        EarlyReflections,
        Limiter,
        Analyzer,
        Compressor,
        Distortion,
        Chorus,
        Flanger,
        Gain,
        PitchShift,
        Bitcrusher,
    };

    // The options of a new effect in the form that the caller holds them. A read leaves its value as it is when the caller gave no option of the name.
    class Options {
      public:
        virtual ~Options() = default;

        // Refuses an option whose name is none of the names, before any option is read.
        virtual void require(std::span<const std::string_view> names) = 0;
        virtual void read(const char* name, float& value) const = 0;
        virtual void read(const char* name, std::uint32_t& value) const = 0;
        virtual void read(const char* name, Distortion::Shape& value) const = 0;
    };

    // Returns the kind of a name, and throws `std::invalid_argument` with every kind for a name that is none.
    [[nodiscard]] static Kind readKind(std::string_view name);

    // Makes an effect of the kind, with the defaults of its class for what the options leave out. Throws `std::invalid_argument` for a value out of the range of its option.
    [[nodiscard]] static std::shared_ptr<Effect> create(Kind kind, Options& options);

    // Registers the class of every effect, whose properties are the options that change while the effect plays and what it measures.
    static void addTypes(core::TypeRegistry& types);

  private:
    static constexpr std::array<std::string_view, 2> kFilterOptions{"cutoff", "q"};
    static constexpr std::array<std::string_view, 3> kGainFilterOptions{"cutoff", "q", "gain"};
    static constexpr std::array<std::string_view, 5> kDelayOptions{"time", "maxTime", "feedback", "wet", "dry"};
    static constexpr std::array<std::string_view, 5> kReverbOptions{"roomSize", "damping", "width", "wet", "dry"};
    static constexpr std::array<std::string_view, 4> kEarlyReflectionsOptions{"roomSize", "damping", "wet", "dry"};
    static constexpr std::array<std::string_view, 2> kLimiterOptions{"threshold", "release"};
    static constexpr std::array<std::string_view, 4> kAnalyzerOptions{"size", "smoothing", "minDecibels", "maxDecibels"};
    static constexpr std::array<std::string_view, 6> kCompressorOptions{"threshold", "ratio", "knee", "attack", "release", "makeup"};
    static constexpr std::array<std::string_view, 4> kDistortionOptions{"shape", "drive", "wet", "dry"};
    static constexpr std::array<std::string_view, 5> kChorusOptions{"rate", "depth", "delay", "wet", "dry"};
    static constexpr std::array<std::string_view, 6> kFlangerOptions{"rate", "depth", "delay", "feedback", "wet", "dry"};
    static constexpr std::array<std::string_view, 2> kGainOptions{"volume", "pan"};
    static constexpr std::array<std::string_view, 4> kPitchShiftOptions{"semitones", "window", "wet", "dry"};
    static constexpr std::array<std::string_view, 4> kBitcrusherOptions{"bits", "downsample", "wet", "dry"};

    [[nodiscard]] static std::shared_ptr<Effect> createFilter(FilterEffect::Kind kind, Options& options);
    [[nodiscard]] static std::shared_ptr<Effect> createDelay(Options& options);
    [[nodiscard]] static std::shared_ptr<Effect> createReverb(Options& options);
    [[nodiscard]] static std::shared_ptr<Effect> createEarlyReflections(Options& options);
    [[nodiscard]] static std::shared_ptr<Effect> createLimiter(Options& options);
    [[nodiscard]] static std::shared_ptr<Effect> createAnalyzer(Options& options);
    [[nodiscard]] static std::shared_ptr<Effect> createCompressor(Options& options);
    [[nodiscard]] static std::shared_ptr<Effect> createDistortion(Options& options);
    [[nodiscard]] static std::shared_ptr<Effect> createChorus(Options& options);
    [[nodiscard]] static std::shared_ptr<Effect> createFlanger(Options& options);
    [[nodiscard]] static std::shared_ptr<Effect> createGain(Options& options);
    [[nodiscard]] static std::shared_ptr<Effect> createPitchShift(Options& options);
    [[nodiscard]] static std::shared_ptr<Effect> createBitcrusher(Options& options);
};

} // namespace haylen::audio

namespace haylen::core {

template <> struct EnumNames<audio::EffectFactory::Kind> : EnumTable<audio::EffectFactory::Kind> {
    static constexpr std::array<Entry, 20> kNames{{{"lowpass", Value::Lowpass}, {"highpass", Value::Highpass}, {"bandpass", Value::Bandpass}, {"notch", Value::Notch}, {"allpass", Value::Allpass}, {"peak", Value::Peak}, {"lowShelf", Value::LowShelf}, {"highShelf", Value::HighShelf}, {"delay", Value::Delay}, {"reverb", Value::Reverb}, {"earlyReflections", Value::EarlyReflections}, {"limiter", Value::Limiter}, {"analyzer", Value::Analyzer}, {"compressor", Value::Compressor}, {"distortion", Value::Distortion}, {"chorus", Value::Chorus}, {"flanger", Value::Flanger}, {"gain", Value::Gain}, {"pitchShift", Value::PitchShift}, {"bitcrusher", Value::Bitcrusher}}};
};

} // namespace haylen::core
