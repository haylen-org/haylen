#pragma once

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/audio/Analyzer.hpp"
#include "haylen/audio/Bitcrusher.hpp"
#include "haylen/audio/Chorus.hpp"
#include "haylen/audio/Compressor.hpp"
#include "haylen/audio/Delay.hpp"
#include "haylen/audio/Distortion.hpp"
#include "haylen/audio/EarlyReflections.hpp"
#include "haylen/audio/Filter.hpp"
#include "haylen/audio/Flanger.hpp"
#include "haylen/audio/Gain.hpp"
#include "haylen/audio/Limiter.hpp"
#include "haylen/audio/PitchShift.hpp"
#include "haylen/audio/Reverb.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua {

template <> struct Type<haylen::audio::Filter> {
    static constexpr const char* kName = "haylen.Filter";
    using Storage = std::shared_ptr<haylen::audio::Filter>;
};

template <> struct Type<haylen::audio::Delay> {
    static constexpr const char* kName = "haylen.Delay";
    using Storage = std::shared_ptr<haylen::audio::Delay>;
};

template <> struct Type<haylen::audio::Reverb> {
    static constexpr const char* kName = "haylen.Reverb";
    using Storage = std::shared_ptr<haylen::audio::Reverb>;
};

template <> struct Type<haylen::audio::EarlyReflections> {
    static constexpr const char* kName = "haylen.EarlyReflections";
    using Storage = std::shared_ptr<haylen::audio::EarlyReflections>;
};

template <> struct Type<haylen::audio::Limiter> {
    static constexpr const char* kName = "haylen.Limiter";
    using Storage = std::shared_ptr<haylen::audio::Limiter>;
};

template <> struct Type<haylen::audio::Analyzer> {
    static constexpr const char* kName = "haylen.Analyzer";
    using Storage = std::shared_ptr<haylen::audio::Analyzer>;
};

template <> struct Type<haylen::audio::Compressor> {
    static constexpr const char* kName = "haylen.Compressor";
    using Storage = std::shared_ptr<haylen::audio::Compressor>;
};

template <> struct Type<haylen::audio::Distortion> {
    static constexpr const char* kName = "haylen.Distortion";
    using Storage = std::shared_ptr<haylen::audio::Distortion>;
};

template <> struct Type<haylen::audio::Chorus> {
    static constexpr const char* kName = "haylen.Chorus";
    using Storage = std::shared_ptr<haylen::audio::Chorus>;
};

template <> struct Type<haylen::audio::Flanger> {
    static constexpr const char* kName = "haylen.Flanger";
    using Storage = std::shared_ptr<haylen::audio::Flanger>;
};

template <> struct Type<haylen::audio::Gain> {
    static constexpr const char* kName = "haylen.Gain";
    using Storage = std::shared_ptr<haylen::audio::Gain>;
};

template <> struct Type<haylen::audio::PitchShift> {
    static constexpr const char* kName = "haylen.PitchShift";
    using Storage = std::shared_ptr<haylen::audio::PitchShift>;
};

template <> struct Type<haylen::audio::Bitcrusher> {
    static constexpr const char* kName = "haylen.Bitcrusher";
    using Storage = std::shared_ptr<haylen::audio::Bitcrusher>;
};

} // namespace haylen::lua

namespace haylen::lua::audio {

// Installs the classes of the built-in effects of `haylen.audio`, whose parameters are properties that tweens animate natively, and reads the chains of effects that a list of effects and descriptions makes.
class EffectBinding final {
  public:
    // The kinds of the effects that are no filter, which `newEffect` and the descriptions of a chain name.
    enum class Kind : std::uint8_t {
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

    static void install(lua_State* L);

    // Creates an effect with `newEffect(kind, options)`.
    static int newEffect(lua_State* L);

    // Creates the effects of a chain with `newEffects(list)` and returns them in order, with the named ones also under their names.
    static int newEffects(lua_State* L);

    // Returns the effects of the list at the index, each an effect or a description table `{kind, name, ...}` that makes one. The sentence names the list in the error of a wrong entry.
    [[nodiscard]] static std::vector<std::shared_ptr<haylen::audio::Effect>> readChain(lua_State* L, int index, const char* sentence);

    // Returns the effect of any effect class at the index, or null for another value.
    [[nodiscard]] static std::shared_ptr<haylen::audio::Effect> test(lua_State* L, int index);

    // Returns the effect of any effect class at the index, or raises an argument error.
    [[nodiscard]] static std::shared_ptr<haylen::audio::Effect> check(lua_State* L, int index);
    static void push(lua_State* L, const std::shared_ptr<haylen::audio::Effect>& effect);

  private:
    // The classes of the effects that Lua knows, which the lookups of an effect try in order.
    template <typename... T> struct Classes {
        [[nodiscard]] static std::shared_ptr<haylen::audio::Effect> test(lua_State* L, int index) {
            std::shared_ptr<haylen::audio::Effect> effect;
            ((effect = effect ? effect : testOne<T>(L, index)), ...);
            return effect;
        }
        [[nodiscard]] static bool push(lua_State* L, const std::shared_ptr<haylen::audio::Effect>& effect) {
            return (pushOne<T>(L, effect) || ...);
        }
    };
    using Known = Classes<haylen::audio::Filter, haylen::audio::Delay, haylen::audio::Reverb, haylen::audio::EarlyReflections, haylen::audio::Limiter, haylen::audio::Analyzer, haylen::audio::Compressor, haylen::audio::Distortion, haylen::audio::Chorus, haylen::audio::Flanger, haylen::audio::Gain, haylen::audio::PitchShift, haylen::audio::Bitcrusher>;

    static constexpr std::array<std::string_view, 2> kEntryFields{"kind", "name"};
    static constexpr std::array<std::string_view, 2> kFilterFields{"cutoff", "q"};
    static constexpr std::array<std::string_view, 3> kGainFilterFields{"cutoff", "q", "gain"};
    static constexpr std::array<std::string_view, 5> kDelayFields{"time", "maxTime", "feedback", "wet", "dry"};
    static constexpr std::array<std::string_view, 5> kReverbFields{"roomSize", "damping", "width", "wet", "dry"};
    static constexpr std::array<std::string_view, 4> kEarlyReflectionsFields{"roomSize", "damping", "wet", "dry"};
    static constexpr std::array<std::string_view, 2> kLimiterFields{"threshold", "release"};
    static constexpr std::array<std::string_view, 4> kAnalyzerFields{"size", "smoothing", "minDecibels", "maxDecibels"};
    static constexpr std::array<std::string_view, 6> kCompressorFields{"threshold", "ratio", "knee", "attack", "release", "makeup"};
    static constexpr std::array<std::string_view, 4> kDistortionFields{"shape", "drive", "wet", "dry"};
    static constexpr std::array<std::string_view, 5> kChorusFields{"rate", "depth", "delay", "wet", "dry"};
    static constexpr std::array<std::string_view, 6> kFlangerFields{"rate", "depth", "delay", "feedback", "wet", "dry"};
    static constexpr std::array<std::string_view, 2> kGainFields{"volume", "pan"};
    static constexpr std::array<std::string_view, 4> kPitchShiftFields{"semitones", "window", "wet", "dry"};
    static constexpr std::array<std::string_view, 4> kBitcrusherFields{"bits", "downsample", "wet", "dry"};

    template <typename T> [[nodiscard]] static std::shared_ptr<haylen::audio::Effect> testOne(lua_State* L, int index) {
        if (lua::Userdata::test<T>(L, index) == nullptr) {
            return nullptr;
        }

        return lua::Userdata::checkShared<T>(L, index);
    }
    template <typename T> [[nodiscard]] static bool pushOne(lua_State* L, const std::shared_ptr<haylen::audio::Effect>& effect) {
        std::shared_ptr<T> typed = std::dynamic_pointer_cast<T>(effect);
        if (!typed) {
            return false;
        }

        lua::Stack::push(L, std::move(typed));
        return true;
    }

    static void make(lua_State* L, std::string_view kind, int index, lua::Table::FieldNames extra);
    static void makeKind(lua_State* L, Kind kind, int index, lua::Table::FieldNames extra);

    static void newFilter(lua_State* L, haylen::audio::Filter::Kind kind, int index, lua::Table::FieldNames extra);
    static void newDelay(lua_State* L, int index, lua::Table::FieldNames extra);
    static void newReverb(lua_State* L, int index, lua::Table::FieldNames extra);
    static void newEarlyReflections(lua_State* L, int index, lua::Table::FieldNames extra);
    static void newLimiter(lua_State* L, int index, lua::Table::FieldNames extra);
    static void newAnalyzer(lua_State* L, int index, lua::Table::FieldNames extra);
    static void newCompressor(lua_State* L, int index, lua::Table::FieldNames extra);
    static void newDistortion(lua_State* L, int index, lua::Table::FieldNames extra);
    static void newChorus(lua_State* L, int index, lua::Table::FieldNames extra);
    static void newFlanger(lua_State* L, int index, lua::Table::FieldNames extra);
    static void newGain(lua_State* L, int index, lua::Table::FieldNames extra);
    static void newPitchShift(lua_State* L, int index, lua::Table::FieldNames extra);
    static void newBitcrusher(lua_State* L, int index, lua::Table::FieldNames extra);
    static int reduction(lua_State* L);
    static int compressorReduction(lua_State* L);
    static int frequencies(lua_State* L);
    static int waveform(lua_State* L);

    static int filterKind(lua_State* L);

    template <typename T> static int attached(lua_State* L);
    template <typename T> static int tail(lua_State* L);
};

} // namespace haylen::lua::audio

namespace haylen::core {

template <> struct EnumNames<haylen::lua::audio::EffectBinding::Kind> : EnumTable<haylen::lua::audio::EffectBinding::Kind> {
    static constexpr std::array<Entry, 12> kNames{{{"delay", Value::Delay}, {"reverb", Value::Reverb}, {"earlyReflections", Value::EarlyReflections}, {"limiter", Value::Limiter}, {"analyzer", Value::Analyzer}, {"compressor", Value::Compressor}, {"distortion", Value::Distortion}, {"chorus", Value::Chorus}, {"flanger", Value::Flanger}, {"gain", Value::Gain}, {"pitchShift", Value::PitchShift}, {"bitcrusher", Value::Bitcrusher}}};
};

} // namespace haylen::core
