#include "audio/EffectBinding.hpp"

#include <format>
#include <optional>
#include <stdexcept>
#include <string>

#include "core/FloatBufferBinding.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::audio {

int EffectBinding::newEffect(lua_State* L) {
    const auto kind = lua::Stack::read<std::string_view>(L, 1);
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
    }

    make(L, kind, 2, {});
    return 1;
}

// Pushes the effect of the kind made from the options at the index, a table or nothing.
void EffectBinding::make(lua_State* L, std::string_view kind, int index, lua::Table::FieldNames extra) {
    if (const std::optional<Kind> effect = haylen::core::EnumNames<Kind>::fromName(kind)) {
        makeKind(L, *effect, index, extra);
        return;
    }

    const std::optional<haylen::audio::Filter::Kind> filter = haylen::core::EnumNames<haylen::audio::Filter::Kind>::fromName(kind);
    if (!filter) {
        throw std::invalid_argument("The audio effect must be \"lowpass\", \"highpass\", \"bandpass\", \"notch\", \"peak\", \"lowShelf\", \"highShelf\", \"delay\", \"reverb\", \"earlyReflections\", \"limiter\", \"analyzer\", \"compressor\", \"distortion\", \"chorus\", \"flanger\", \"gain\", \"pitchShift\" or \"bitcrusher\", not \"" + std::string(kind) + "\".");
    }

    newFilter(L, *filter, index, extra);
}

void EffectBinding::makeKind(lua_State* L, Kind kind, int index, lua::Table::FieldNames extra) {
    switch (kind) {
    case Kind::Delay:
        newDelay(L, index, extra);
        return;
    case Kind::Reverb:
        newReverb(L, index, extra);
        return;
    case Kind::EarlyReflections:
        newEarlyReflections(L, index, extra);
        return;
    case Kind::Limiter:
        newLimiter(L, index, extra);
        return;
    case Kind::Analyzer:
        newAnalyzer(L, index, extra);
        return;
    case Kind::Compressor:
        newCompressor(L, index, extra);
        return;
    case Kind::Distortion:
        newDistortion(L, index, extra);
        return;
    case Kind::Chorus:
        newChorus(L, index, extra);
        return;
    case Kind::Flanger:
        newFlanger(L, index, extra);
        return;
    case Kind::Gain:
        newGain(L, index, extra);
        return;
    case Kind::PitchShift:
        newPitchShift(L, index, extra);
        return;
    case Kind::Bitcrusher:
        newBitcrusher(L, index, extra);
        return;
    }
}

// A list holds effects and description tables in the order of the chain, and a description with a `name` also puts its effect under that name.
int EffectBinding::newEffects(lua_State* L) {
    const std::vector<std::shared_ptr<haylen::audio::Effect>> chain = readChain(L, 1, "The effects of a chain are a list of audio effects and descriptions of them.");
    lua_createtable(L, static_cast<int>(chain.size()), 0);
    const int result = lua_gettop(L);
    for (std::size_t place = 0; place < chain.size(); ++place) {
        push(L, chain[place]);
        lua_rawseti(L, result, static_cast<lua_Integer>(place + 1));

        lua_geti(L, 1, static_cast<lua_Integer>(place + 1));
        if (lua_istable(L, -1) && lua_getfield(L, -1, "name") != LUA_TNIL) {
            if (lua_type(L, -1) != LUA_TSTRING) {
                throw std::runtime_error(std::format("The name of entry {} of the chain must be a string.", place + 1));
            }

            push(L, chain[place]);
            lua_rawset(L, result);
            lua_pop(L, 1);
            continue;
        }

        lua_pop(L, lua_istable(L, -1) ? 2 : 1);
    }

    return 1;
}

std::vector<std::shared_ptr<haylen::audio::Effect>> EffectBinding::readChain(lua_State* L, int index, const char* sentence) {
    const int list = lua_absindex(L, index);
    if (!lua_istable(L, list)) {
        throw std::runtime_error(sentence);
    }

    std::vector<std::shared_ptr<haylen::audio::Effect>> chain;
    const lua_Integer count = luaL_len(L, list);
    for (lua_Integer place = 1; place <= count; ++place) {
        lua_geti(L, list, place);
        std::shared_ptr<haylen::audio::Effect> effect = test(L, -1);
        if (!effect && lua_istable(L, -1)) {
            const int entry = lua_gettop(L);
            if (lua_getfield(L, entry, "kind") != LUA_TSTRING) {
                throw std::runtime_error(std::format("Entry {} of the chain describes an effect without the string \"kind\" that names it.", place));
            }

            const std::string kind = lua_tostring(L, -1);
            lua_pop(L, 1);
            make(L, kind, entry, kEntryFields);
            effect = check(L, -1);
            lua_pop(L, 1);
        }

        if (!effect) {
            throw std::runtime_error(sentence);
        }

        chain.push_back(std::move(effect));
        lua_pop(L, 1);
    }

    return chain;
}

void EffectBinding::newFilter(lua_State* L, haylen::audio::Filter::Kind kind, int index, lua::Table::FieldNames extra) {
    haylen::audio::Filter::Settings settings;
    if (lua_istable(L, index)) {
        const bool gain = kind == haylen::audio::Filter::Kind::Peak || kind == haylen::audio::Filter::Kind::LowShelf || kind == haylen::audio::Filter::Kind::HighShelf;
        const lua::Options fields(L, index, {gain ? lua::Table::FieldNames(kGainFilterFields) : lua::Table::FieldNames(kFilterFields), extra});
        fields.read("cutoff", settings.cutoff);
        fields.read("q", settings.q);
        fields.read("gain", settings.gain);
    }

    lua::Userdata::emplace<haylen::audio::Filter>(L, std::make_shared<haylen::audio::Filter>(kind, settings));
}

void EffectBinding::newDelay(lua_State* L, int index, lua::Table::FieldNames extra) {
    haylen::audio::Delay::Settings settings;
    if (lua_istable(L, index)) {
        const lua::Options fields(L, index, {kDelayFields, extra});
        fields.read("time", settings.time);
        fields.read("maxTime", settings.maxTime);
        fields.read("feedback", settings.feedback);
        fields.read("wet", settings.wet);
        fields.read("dry", settings.dry);
    }

    lua::Userdata::emplace<haylen::audio::Delay>(L, std::make_shared<haylen::audio::Delay>(settings));
}

void EffectBinding::newReverb(lua_State* L, int index, lua::Table::FieldNames extra) {
    haylen::audio::Reverb::Settings settings;
    if (lua_istable(L, index)) {
        const lua::Options fields(L, index, {kReverbFields, extra});
        fields.read("roomSize", settings.roomSize);
        fields.read("damping", settings.damping);
        fields.read("width", settings.width);
        fields.read("wet", settings.wet);
        fields.read("dry", settings.dry);
    }

    lua::Userdata::emplace<haylen::audio::Reverb>(L, std::make_shared<haylen::audio::Reverb>(settings));
}

void EffectBinding::newEarlyReflections(lua_State* L, int index, lua::Table::FieldNames extra) {
    haylen::audio::EarlyReflections::Settings settings;
    if (lua_istable(L, index)) {
        const lua::Options fields(L, index, {kEarlyReflectionsFields, extra});
        fields.read("roomSize", settings.roomSize);
        fields.read("damping", settings.damping);
        fields.read("wet", settings.wet);
        fields.read("dry", settings.dry);
    }

    lua::Userdata::emplace<haylen::audio::EarlyReflections>(L, std::make_shared<haylen::audio::EarlyReflections>(settings));
}

void EffectBinding::newLimiter(lua_State* L, int index, lua::Table::FieldNames extra) {
    haylen::audio::Limiter::Settings settings;
    if (lua_istable(L, index)) {
        const lua::Options fields(L, index, {kLimiterFields, extra});
        fields.read("threshold", settings.threshold);
        fields.read("release", settings.release);
    }

    lua::Userdata::emplace<haylen::audio::Limiter>(L, std::make_shared<haylen::audio::Limiter>(settings));
}

void EffectBinding::newAnalyzer(lua_State* L, int index, lua::Table::FieldNames extra) {
    haylen::audio::Analyzer::Settings settings;
    if (lua_istable(L, index)) {
        const lua::Options fields(L, index, {kAnalyzerFields, extra});
        fields.read("size", settings.size);
        fields.read("smoothing", settings.smoothing);
        fields.read("minDecibels", settings.minDecibels);
        fields.read("maxDecibels", settings.maxDecibels);
    }

    lua::Userdata::emplace<haylen::audio::Analyzer>(L, std::make_shared<haylen::audio::Analyzer>(settings));
}

void EffectBinding::newCompressor(lua_State* L, int index, lua::Table::FieldNames extra) {
    haylen::audio::Compressor::Settings settings;
    if (lua_istable(L, index)) {
        const lua::Options fields(L, index, {kCompressorFields, extra});
        fields.read("threshold", settings.threshold);
        fields.read("ratio", settings.ratio);
        fields.read("knee", settings.knee);
        fields.read("attack", settings.attack);
        fields.read("release", settings.release);
        fields.read("makeup", settings.makeup);
    }

    lua::Userdata::emplace<haylen::audio::Compressor>(L, std::make_shared<haylen::audio::Compressor>(settings));
}

void EffectBinding::newDistortion(lua_State* L, int index, lua::Table::FieldNames extra) {
    haylen::audio::Distortion::Settings settings;
    if (lua_istable(L, index)) {
        const lua::Options fields(L, index, {kDistortionFields, extra});
        fields.read("shape", settings.shape);
        fields.read("drive", settings.drive);
        fields.read("wet", settings.wet);
        fields.read("dry", settings.dry);
    }

    lua::Userdata::emplace<haylen::audio::Distortion>(L, std::make_shared<haylen::audio::Distortion>(settings));
}

void EffectBinding::newChorus(lua_State* L, int index, lua::Table::FieldNames extra) {
    haylen::audio::Chorus::Settings settings;
    if (lua_istable(L, index)) {
        const lua::Options fields(L, index, {kChorusFields, extra});
        fields.read("rate", settings.rate);
        fields.read("depth", settings.depth);
        fields.read("delay", settings.delay);
        fields.read("wet", settings.wet);
        fields.read("dry", settings.dry);
    }

    lua::Userdata::emplace<haylen::audio::Chorus>(L, std::make_shared<haylen::audio::Chorus>(settings));
}

void EffectBinding::newFlanger(lua_State* L, int index, lua::Table::FieldNames extra) {
    haylen::audio::Flanger::Settings settings;
    if (lua_istable(L, index)) {
        const lua::Options fields(L, index, {kFlangerFields, extra});
        fields.read("rate", settings.rate);
        fields.read("depth", settings.depth);
        fields.read("delay", settings.delay);
        fields.read("feedback", settings.feedback);
        fields.read("wet", settings.wet);
        fields.read("dry", settings.dry);
    }

    lua::Userdata::emplace<haylen::audio::Flanger>(L, std::make_shared<haylen::audio::Flanger>(settings));
}

void EffectBinding::newGain(lua_State* L, int index, lua::Table::FieldNames extra) {
    haylen::audio::Gain::Settings settings;
    if (lua_istable(L, index)) {
        const lua::Options fields(L, index, {kGainFields, extra});
        fields.read("volume", settings.volume);
        fields.read("pan", settings.pan);
    }

    lua::Userdata::emplace<haylen::audio::Gain>(L, std::make_shared<haylen::audio::Gain>(settings));
}

void EffectBinding::newPitchShift(lua_State* L, int index, lua::Table::FieldNames extra) {
    haylen::audio::PitchShift::Settings settings;
    if (lua_istable(L, index)) {
        const lua::Options fields(L, index, {kPitchShiftFields, extra});
        fields.read("semitones", settings.semitones);
        fields.read("window", settings.window);
        fields.read("wet", settings.wet);
        fields.read("dry", settings.dry);
    }

    lua::Userdata::emplace<haylen::audio::PitchShift>(L, std::make_shared<haylen::audio::PitchShift>(settings));
}

void EffectBinding::newBitcrusher(lua_State* L, int index, lua::Table::FieldNames extra) {
    haylen::audio::Bitcrusher::Settings settings;
    if (lua_istable(L, index)) {
        const lua::Options fields(L, index, {kBitcrusherFields, extra});
        fields.read("bits", settings.bits);
        fields.read("downsample", settings.downsample);
        fields.read("wet", settings.wet);
        fields.read("dry", settings.dry);
    }

    lua::Userdata::emplace<haylen::audio::Bitcrusher>(L, std::make_shared<haylen::audio::Bitcrusher>(settings));
}

// Writes the levels of the frequency bins of the newest spectrum into a float buffer of `haylen.collections` with `frequencies(buffer)`, from its first value, and returns how many it wrote.
int EffectBinding::frequencies(lua_State* L) {
    haylen::audio::Analyzer& analyzer = lua::Userdata::check<haylen::audio::Analyzer>(L, 1);
    lua::Stack::push(L, analyzer.readFrequencies(lua::Userdata::check<haylen::core::FloatBuffer>(L, 2).getValues()));
    return 1;
}

// Writes the newest samples into a float buffer of `haylen.collections` with `waveform(buffer)`, from its first value, and returns how many it wrote.
int EffectBinding::waveform(lua_State* L) {
    haylen::audio::Analyzer& analyzer = lua::Userdata::check<haylen::audio::Analyzer>(L, 1);
    lua::Stack::push(L, analyzer.readWaveform(lua::Userdata::check<haylen::core::FloatBuffer>(L, 2).getValues()));
    return 1;
}

int EffectBinding::reduction(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::audio::Limiter>(L, 1).getReduction());
    return 1;
}

int EffectBinding::compressorReduction(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::audio::Compressor>(L, 1).getReduction());
    return 1;
}

std::shared_ptr<haylen::audio::Effect> EffectBinding::test(lua_State* L, int index) {
    return Known::test(L, index);
}

std::shared_ptr<haylen::audio::Effect> EffectBinding::check(lua_State* L, int index) {
    std::shared_ptr<haylen::audio::Effect> effect = test(L, index);
    if (!effect) {
        luaL_typeerror(L, index, "audio effect");
    }

    return effect;
}

void EffectBinding::push(lua_State* L, const std::shared_ptr<haylen::audio::Effect>& effect) {
    if (!Known::push(L, effect)) {
        throw std::invalid_argument("The audio effect has no Lua class.");
    }
}

int EffectBinding::filterKind(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::audio::Filter>(L, 1).getKind());
    return 1;
}

template <typename T> int EffectBinding::attached(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<T>(L, 1).isAttached());
    return 1;
}

template <typename T> int EffectBinding::tail(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<T>(L, 1).getTail());
    return 1;
}

void EffectBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::audio::Filter>(L).property("kind", &lua::Binding::native<&filterKind>).accessor<&haylen::audio::Filter::getCutoff, &haylen::audio::Filter::setCutoff>("cutoff").accessor<&haylen::audio::Filter::getQ, &haylen::audio::Filter::setQ>("q").accessor<&haylen::audio::Filter::getGain, &haylen::audio::Filter::setGain>("gain").property("attached", &lua::Binding::native<&attached<haylen::audio::Filter>>).property("tail", &lua::Binding::native<&tail<haylen::audio::Filter>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::audio::Filter>>).install();
    lua::ClassBuilder<haylen::audio::Delay>(L).accessor<&haylen::audio::Delay::getTime, &haylen::audio::Delay::setTime>("time").property("maxTime", &lua::Binding::method<&haylen::audio::Delay::getMaxTime>).accessor<&haylen::audio::Delay::getFeedback, &haylen::audio::Delay::setFeedback>("feedback").accessor<&haylen::audio::Delay::getWet, &haylen::audio::Delay::setWet>("wet").accessor<&haylen::audio::Delay::getDry, &haylen::audio::Delay::setDry>("dry").property("attached", &lua::Binding::native<&attached<haylen::audio::Delay>>).property("tail", &lua::Binding::native<&tail<haylen::audio::Delay>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::audio::Delay>>).install();
    lua::ClassBuilder<haylen::audio::Reverb>(L).accessor<&haylen::audio::Reverb::getRoomSize, &haylen::audio::Reverb::setRoomSize>("roomSize").accessor<&haylen::audio::Reverb::getDamping, &haylen::audio::Reverb::setDamping>("damping").accessor<&haylen::audio::Reverb::getWidth, &haylen::audio::Reverb::setWidth>("width").accessor<&haylen::audio::Reverb::getWet, &haylen::audio::Reverb::setWet>("wet").accessor<&haylen::audio::Reverb::getDry, &haylen::audio::Reverb::setDry>("dry").property("attached", &lua::Binding::native<&attached<haylen::audio::Reverb>>).property("tail", &lua::Binding::native<&tail<haylen::audio::Reverb>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::audio::Reverb>>).install();
    lua::ClassBuilder<haylen::audio::EarlyReflections>(L).accessor<&haylen::audio::EarlyReflections::getRoomSize, &haylen::audio::EarlyReflections::setRoomSize>("roomSize").accessor<&haylen::audio::EarlyReflections::getDamping, &haylen::audio::EarlyReflections::setDamping>("damping").accessor<&haylen::audio::EarlyReflections::getWet, &haylen::audio::EarlyReflections::setWet>("wet").accessor<&haylen::audio::EarlyReflections::getDry, &haylen::audio::EarlyReflections::setDry>("dry").property("attached", &lua::Binding::native<&attached<haylen::audio::EarlyReflections>>).property("tail", &lua::Binding::native<&tail<haylen::audio::EarlyReflections>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::audio::EarlyReflections>>).install();
    lua::ClassBuilder<haylen::audio::Limiter>(L).accessor<&haylen::audio::Limiter::getThreshold, &haylen::audio::Limiter::setThreshold>("threshold").accessor<&haylen::audio::Limiter::getRelease, &haylen::audio::Limiter::setRelease>("release").property("reduction", &lua::Binding::native<&reduction>).property("attached", &lua::Binding::native<&attached<haylen::audio::Limiter>>).property("tail", &lua::Binding::native<&tail<haylen::audio::Limiter>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::audio::Limiter>>).install();
    lua::ClassBuilder<haylen::audio::Analyzer>(L).function("frequencies", &lua::Binding::native<&frequencies>).function("waveform", &lua::Binding::native<&waveform>).property("size", &lua::Binding::method<&haylen::audio::Analyzer::getSize>).property("bins", &lua::Binding::method<&haylen::audio::Analyzer::getBins>).property("sampleRate", &lua::Binding::method<&haylen::audio::Analyzer::getSampleRate>).property("binWidth", &lua::Binding::method<&haylen::audio::Analyzer::getBinWidth>).accessor<&haylen::audio::Analyzer::getSmoothing, &haylen::audio::Analyzer::setSmoothing>("smoothing").accessor<&haylen::audio::Analyzer::getMinDecibels, &haylen::audio::Analyzer::setMinDecibels>("minDecibels").accessor<&haylen::audio::Analyzer::getMaxDecibels, &haylen::audio::Analyzer::setMaxDecibels>("maxDecibels").property("attached", &lua::Binding::native<&attached<haylen::audio::Analyzer>>).property("tail", &lua::Binding::native<&tail<haylen::audio::Analyzer>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::audio::Analyzer>>).install();
    lua::ClassBuilder<haylen::audio::Compressor>(L).accessor<&haylen::audio::Compressor::getThreshold, &haylen::audio::Compressor::setThreshold>("threshold").accessor<&haylen::audio::Compressor::getRatio, &haylen::audio::Compressor::setRatio>("ratio").accessor<&haylen::audio::Compressor::getKnee, &haylen::audio::Compressor::setKnee>("knee").accessor<&haylen::audio::Compressor::getAttack, &haylen::audio::Compressor::setAttack>("attack").accessor<&haylen::audio::Compressor::getRelease, &haylen::audio::Compressor::setRelease>("release").accessor<&haylen::audio::Compressor::getMakeup, &haylen::audio::Compressor::setMakeup>("makeup").property("reduction", &lua::Binding::native<&compressorReduction>).property("attached", &lua::Binding::native<&attached<haylen::audio::Compressor>>).property("tail", &lua::Binding::native<&tail<haylen::audio::Compressor>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::audio::Compressor>>).install();
    lua::ClassBuilder<haylen::audio::Distortion>(L).accessor<&haylen::audio::Distortion::getShape, &haylen::audio::Distortion::setShape>("shape").accessor<&haylen::audio::Distortion::getDrive, &haylen::audio::Distortion::setDrive>("drive").accessor<&haylen::audio::Distortion::getWet, &haylen::audio::Distortion::setWet>("wet").accessor<&haylen::audio::Distortion::getDry, &haylen::audio::Distortion::setDry>("dry").property("attached", &lua::Binding::native<&attached<haylen::audio::Distortion>>).property("tail", &lua::Binding::native<&tail<haylen::audio::Distortion>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::audio::Distortion>>).install();
    lua::ClassBuilder<haylen::audio::Chorus>(L).accessor<&haylen::audio::Chorus::getRate, &haylen::audio::Chorus::setRate>("rate").accessor<&haylen::audio::Chorus::getDepth, &haylen::audio::Chorus::setDepth>("depth").accessor<&haylen::audio::Chorus::getDelay, &haylen::audio::Chorus::setDelay>("delay").accessor<&haylen::audio::Chorus::getWet, &haylen::audio::Chorus::setWet>("wet").accessor<&haylen::audio::Chorus::getDry, &haylen::audio::Chorus::setDry>("dry").property("attached", &lua::Binding::native<&attached<haylen::audio::Chorus>>).property("tail", &lua::Binding::native<&tail<haylen::audio::Chorus>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::audio::Chorus>>).install();
    lua::ClassBuilder<haylen::audio::Flanger>(L).accessor<&haylen::audio::Flanger::getRate, &haylen::audio::Flanger::setRate>("rate").accessor<&haylen::audio::Flanger::getDepth, &haylen::audio::Flanger::setDepth>("depth").accessor<&haylen::audio::Flanger::getDelay, &haylen::audio::Flanger::setDelay>("delay").accessor<&haylen::audio::Flanger::getFeedback, &haylen::audio::Flanger::setFeedback>("feedback").accessor<&haylen::audio::Flanger::getWet, &haylen::audio::Flanger::setWet>("wet").accessor<&haylen::audio::Flanger::getDry, &haylen::audio::Flanger::setDry>("dry").property("attached", &lua::Binding::native<&attached<haylen::audio::Flanger>>).property("tail", &lua::Binding::native<&tail<haylen::audio::Flanger>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::audio::Flanger>>).install();
    lua::ClassBuilder<haylen::audio::Gain>(L).accessor<&haylen::audio::Gain::getVolume, &haylen::audio::Gain::setVolume>("volume").accessor<&haylen::audio::Gain::getPan, &haylen::audio::Gain::setPan>("pan").property("attached", &lua::Binding::native<&attached<haylen::audio::Gain>>).property("tail", &lua::Binding::native<&tail<haylen::audio::Gain>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::audio::Gain>>).install();
    lua::ClassBuilder<haylen::audio::PitchShift>(L).accessor<&haylen::audio::PitchShift::getSemitones, &haylen::audio::PitchShift::setSemitones>("semitones").accessor<&haylen::audio::PitchShift::getWindow, &haylen::audio::PitchShift::setWindow>("window").accessor<&haylen::audio::PitchShift::getWet, &haylen::audio::PitchShift::setWet>("wet").accessor<&haylen::audio::PitchShift::getDry, &haylen::audio::PitchShift::setDry>("dry").property("attached", &lua::Binding::native<&attached<haylen::audio::PitchShift>>).property("tail", &lua::Binding::native<&tail<haylen::audio::PitchShift>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::audio::PitchShift>>).install();
    lua::ClassBuilder<haylen::audio::Bitcrusher>(L).accessor<&haylen::audio::Bitcrusher::getBits, &haylen::audio::Bitcrusher::setBits>("bits").accessor<&haylen::audio::Bitcrusher::getDownsample, &haylen::audio::Bitcrusher::setDownsample>("downsample").accessor<&haylen::audio::Bitcrusher::getWet, &haylen::audio::Bitcrusher::setWet>("wet").accessor<&haylen::audio::Bitcrusher::getDry, &haylen::audio::Bitcrusher::setDry>("dry").property("attached", &lua::Binding::native<&attached<haylen::audio::Bitcrusher>>).property("tail", &lua::Binding::native<&tail<haylen::audio::Bitcrusher>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::audio::Bitcrusher>>).install();
}

} // namespace haylen::lua::audio
