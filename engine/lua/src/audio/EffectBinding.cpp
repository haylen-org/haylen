#include "audio/EffectBinding.hpp"

#include <format>
#include <initializer_list>
#include <stdexcept>
#include <string>

#include "core/FloatBufferBinding.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"

namespace haylen::lua::audio {

int EffectBinding::newEffect(lua_State* L) {
    const auto kind = lua::Stack::read<std::string_view>(L, 1);
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
    }

    push(L, make(L, kind, 2, {}));
    return 1;
}

std::shared_ptr<haylen::audio::Effect> EffectBinding::make(lua_State* L, std::string_view kind, int index, lua::Table::FieldNames extra) {
    TableOptions options(L, index, extra);
    return haylen::audio::EffectFactory::create(haylen::audio::EffectFactory::readKind(kind), options);
}

void EffectBinding::TableOptions::require(std::span<const std::string_view> names) {
    if (lua_istable(state, table)) {
        options.emplace(state, table, std::initializer_list<lua::Table::FieldNames>{lua::Table::FieldNames(names), extraNames});
    }
}

void EffectBinding::TableOptions::read(const char* name, float& value) const {
    if (options) {
        options->read(name, value);
    }
}

void EffectBinding::TableOptions::read(const char* name, std::uint32_t& value) const {
    if (options) {
        options->read(name, value);
    }
}

void EffectBinding::TableOptions::read(const char* name, haylen::audio::Distortion::Shape& value) const {
    if (options) {
        options->read(name, value);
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
        }

        lua_settop(L, result);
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
            effect = make(L, kind, entry, kEntryFields);
        }

        if (!effect) {
            throw std::runtime_error(sentence);
        }

        chain.push_back(std::move(effect));
        lua_pop(L, 1);
    }

    return chain;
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
        lua::ValueCheck::failType(L, index, "audio effect");
    }

    return effect;
}

void EffectBinding::push(lua_State* L, const std::shared_ptr<haylen::audio::Effect>& effect) {
    if (!Known::push(L, effect)) {
        throw std::invalid_argument("The audio effect has no Lua class.");
    }
}

int EffectBinding::filterKind(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::audio::FilterEffect>(L, 1).getKind());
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
    lua::ClassBuilder<haylen::audio::FilterEffect>(L).property("kind", &lua::Binding::native<&filterKind>).accessor<&haylen::audio::FilterEffect::getCutoff, &haylen::audio::FilterEffect::setCutoff>("cutoff").accessor<&haylen::audio::FilterEffect::getQ, &haylen::audio::FilterEffect::setQ>("q").accessor<&haylen::audio::FilterEffect::getGain, &haylen::audio::FilterEffect::setGain>("gain").property("attached", &lua::Binding::native<&attached<haylen::audio::FilterEffect>>).property("tail", &lua::Binding::native<&tail<haylen::audio::FilterEffect>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::audio::FilterEffect>>).install();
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
