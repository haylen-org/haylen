#include "audio/EffectBinding.hpp"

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

    if (kind == "delay") {
        newDelay(L);
        return 1;
    }

    if (kind == "reverb") {
        newReverb(L);
        return 1;
    }

    if (kind == "earlyReflections") {
        newEarlyReflections(L);
        return 1;
    }

    if (kind == "limiter") {
        newLimiter(L);
        return 1;
    }

    if (kind == "analyzer") {
        newAnalyzer(L);
        return 1;
    }

    const std::optional<haylen::audio::Filter::Kind> filter = haylen::core::EnumNames<haylen::audio::Filter::Kind>::fromName(kind);
    if (!filter) {
        throw std::invalid_argument("The audio effect must be \"lowpass\", \"highpass\", \"bandpass\", \"notch\", \"peak\", \"lowShelf\", \"highShelf\", \"delay\", \"reverb\", \"earlyReflections\", \"limiter\" or \"analyzer\", not \"" + std::string(kind) + "\".");
    }

    newFilter(L, *filter);
    return 1;
}

void EffectBinding::newFilter(lua_State* L, haylen::audio::Filter::Kind kind) {
    haylen::audio::Filter::Settings settings;
    if (lua_istable(L, 2)) {
        const bool gain = kind == haylen::audio::Filter::Kind::Peak || kind == haylen::audio::Filter::Kind::LowShelf || kind == haylen::audio::Filter::Kind::HighShelf;
        const lua::Options fields(L, 2, {gain ? lua::Table::FieldNames(kGainFilterFields) : lua::Table::FieldNames(kFilterFields)});
        fields.read("cutoff", settings.cutoff);
        fields.read("q", settings.q);
        fields.read("gain", settings.gain);
    }

    lua::Userdata::emplace<haylen::audio::Filter>(L, std::make_shared<haylen::audio::Filter>(kind, settings));
}

void EffectBinding::newDelay(lua_State* L) {
    haylen::audio::Delay::Settings settings;
    if (lua_istable(L, 2)) {
        const lua::Options fields(L, 2, {kDelayFields});
        fields.read("time", settings.time);
        fields.read("maxTime", settings.maxTime);
        fields.read("feedback", settings.feedback);
        fields.read("wet", settings.wet);
        fields.read("dry", settings.dry);
    }

    lua::Userdata::emplace<haylen::audio::Delay>(L, std::make_shared<haylen::audio::Delay>(settings));
}

void EffectBinding::newReverb(lua_State* L) {
    haylen::audio::Reverb::Settings settings;
    if (lua_istable(L, 2)) {
        const lua::Options fields(L, 2, {kReverbFields});
        fields.read("roomSize", settings.roomSize);
        fields.read("damping", settings.damping);
        fields.read("width", settings.width);
        fields.read("wet", settings.wet);
        fields.read("dry", settings.dry);
    }

    lua::Userdata::emplace<haylen::audio::Reverb>(L, std::make_shared<haylen::audio::Reverb>(settings));
}

void EffectBinding::newEarlyReflections(lua_State* L) {
    haylen::audio::EarlyReflections::Settings settings;
    if (lua_istable(L, 2)) {
        const lua::Options fields(L, 2, {kEarlyReflectionsFields});
        fields.read("roomSize", settings.roomSize);
        fields.read("damping", settings.damping);
        fields.read("wet", settings.wet);
        fields.read("dry", settings.dry);
    }

    lua::Userdata::emplace<haylen::audio::EarlyReflections>(L, std::make_shared<haylen::audio::EarlyReflections>(settings));
}

void EffectBinding::newLimiter(lua_State* L) {
    haylen::audio::Limiter::Settings settings;
    if (lua_istable(L, 2)) {
        const lua::Options fields(L, 2, {kLimiterFields});
        fields.read("threshold", settings.threshold);
        fields.read("release", settings.release);
    }

    lua::Userdata::emplace<haylen::audio::Limiter>(L, std::make_shared<haylen::audio::Limiter>(settings));
}

void EffectBinding::newAnalyzer(lua_State* L) {
    haylen::audio::Analyzer::Settings settings;
    if (lua_istable(L, 2)) {
        const lua::Options fields(L, 2, {kAnalyzerFields});
        fields.read("size", settings.size);
        fields.read("smoothing", settings.smoothing);
        fields.read("minDecibels", settings.minDecibels);
        fields.read("maxDecibels", settings.maxDecibels);
    }

    lua::Userdata::emplace<haylen::audio::Analyzer>(L, std::make_shared<haylen::audio::Analyzer>(settings));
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

std::shared_ptr<haylen::audio::Effect> EffectBinding::test(lua_State* L, int index) {
    if (lua::Userdata::test<haylen::audio::Filter>(L, index) != nullptr) {
        return lua::Userdata::checkShared<haylen::audio::Filter>(L, index);
    }

    if (lua::Userdata::test<haylen::audio::Delay>(L, index) != nullptr) {
        return lua::Userdata::checkShared<haylen::audio::Delay>(L, index);
    }

    if (lua::Userdata::test<haylen::audio::Reverb>(L, index) != nullptr) {
        return lua::Userdata::checkShared<haylen::audio::Reverb>(L, index);
    }

    if (lua::Userdata::test<haylen::audio::EarlyReflections>(L, index) != nullptr) {
        return lua::Userdata::checkShared<haylen::audio::EarlyReflections>(L, index);
    }

    if (lua::Userdata::test<haylen::audio::Limiter>(L, index) != nullptr) {
        return lua::Userdata::checkShared<haylen::audio::Limiter>(L, index);
    }

    if (lua::Userdata::test<haylen::audio::Analyzer>(L, index) != nullptr) {
        return lua::Userdata::checkShared<haylen::audio::Analyzer>(L, index);
    }

    return nullptr;
}

std::shared_ptr<haylen::audio::Effect> EffectBinding::check(lua_State* L, int index) {
    std::shared_ptr<haylen::audio::Effect> effect = test(L, index);
    if (!effect) {
        luaL_typeerror(L, index, "audio effect");
    }

    return effect;
}

void EffectBinding::push(lua_State* L, const std::shared_ptr<haylen::audio::Effect>& effect) {
    if (auto filter = std::dynamic_pointer_cast<haylen::audio::Filter>(effect)) {
        lua::Stack::push(L, std::move(filter));
        return;
    }

    if (auto delay = std::dynamic_pointer_cast<haylen::audio::Delay>(effect)) {
        lua::Stack::push(L, std::move(delay));
        return;
    }

    if (auto reverb = std::dynamic_pointer_cast<haylen::audio::Reverb>(effect)) {
        lua::Stack::push(L, std::move(reverb));
        return;
    }

    if (auto reflections = std::dynamic_pointer_cast<haylen::audio::EarlyReflections>(effect)) {
        lua::Stack::push(L, std::move(reflections));
        return;
    }

    if (auto limiter = std::dynamic_pointer_cast<haylen::audio::Limiter>(effect)) {
        lua::Stack::push(L, std::move(limiter));
        return;
    }

    if (auto analyzer = std::dynamic_pointer_cast<haylen::audio::Analyzer>(effect)) {
        lua::Stack::push(L, std::move(analyzer));
        return;
    }

    throw std::invalid_argument("The audio effect has no Lua class.");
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
    lua::ClassBuilder<haylen::audio::Filter>(L).property("kind", &filterKind).accessor<&haylen::audio::Filter::getCutoff, &haylen::audio::Filter::setCutoff>("cutoff").accessor<&haylen::audio::Filter::getQ, &haylen::audio::Filter::setQ>("q").accessor<&haylen::audio::Filter::getGain, &haylen::audio::Filter::setGain>("gain").property("attached", &attached<haylen::audio::Filter>).property("tail", &tail<haylen::audio::Filter>).meta("__eq", &lua::Userdata::equal<haylen::audio::Filter>).install();
    lua::ClassBuilder<haylen::audio::Delay>(L).accessor<&haylen::audio::Delay::getTime, &haylen::audio::Delay::setTime>("time").property("maxTime", &lua::Binding::method<&haylen::audio::Delay::getMaxTime>).accessor<&haylen::audio::Delay::getFeedback, &haylen::audio::Delay::setFeedback>("feedback").accessor<&haylen::audio::Delay::getWet, &haylen::audio::Delay::setWet>("wet").accessor<&haylen::audio::Delay::getDry, &haylen::audio::Delay::setDry>("dry").property("attached", &attached<haylen::audio::Delay>).property("tail", &tail<haylen::audio::Delay>).meta("__eq", &lua::Userdata::equal<haylen::audio::Delay>).install();
    lua::ClassBuilder<haylen::audio::Reverb>(L).accessor<&haylen::audio::Reverb::getRoomSize, &haylen::audio::Reverb::setRoomSize>("roomSize").accessor<&haylen::audio::Reverb::getDamping, &haylen::audio::Reverb::setDamping>("damping").accessor<&haylen::audio::Reverb::getWidth, &haylen::audio::Reverb::setWidth>("width").accessor<&haylen::audio::Reverb::getWet, &haylen::audio::Reverb::setWet>("wet").accessor<&haylen::audio::Reverb::getDry, &haylen::audio::Reverb::setDry>("dry").property("attached", &attached<haylen::audio::Reverb>).property("tail", &tail<haylen::audio::Reverb>).meta("__eq", &lua::Userdata::equal<haylen::audio::Reverb>).install();
    lua::ClassBuilder<haylen::audio::EarlyReflections>(L).accessor<&haylen::audio::EarlyReflections::getRoomSize, &haylen::audio::EarlyReflections::setRoomSize>("roomSize").accessor<&haylen::audio::EarlyReflections::getDamping, &haylen::audio::EarlyReflections::setDamping>("damping").accessor<&haylen::audio::EarlyReflections::getWet, &haylen::audio::EarlyReflections::setWet>("wet").accessor<&haylen::audio::EarlyReflections::getDry, &haylen::audio::EarlyReflections::setDry>("dry").property("attached", &attached<haylen::audio::EarlyReflections>).property("tail", &tail<haylen::audio::EarlyReflections>).meta("__eq", &lua::Userdata::equal<haylen::audio::EarlyReflections>).install();
    lua::ClassBuilder<haylen::audio::Limiter>(L).accessor<&haylen::audio::Limiter::getThreshold, &haylen::audio::Limiter::setThreshold>("threshold").accessor<&haylen::audio::Limiter::getRelease, &haylen::audio::Limiter::setRelease>("release").property("reduction", &reduction).property("attached", &attached<haylen::audio::Limiter>).property("tail", &tail<haylen::audio::Limiter>).meta("__eq", &lua::Userdata::equal<haylen::audio::Limiter>).install();
    lua::ClassBuilder<haylen::audio::Analyzer>(L).function("frequencies", &lua::Binding::native<&frequencies>).function("waveform", &lua::Binding::native<&waveform>).property("size", &lua::Binding::method<&haylen::audio::Analyzer::getSize>).property("bins", &lua::Binding::method<&haylen::audio::Analyzer::getBins>).property("sampleRate", &lua::Binding::method<&haylen::audio::Analyzer::getSampleRate>).property("binWidth", &lua::Binding::method<&haylen::audio::Analyzer::getBinWidth>).accessor<&haylen::audio::Analyzer::getSmoothing, &haylen::audio::Analyzer::setSmoothing>("smoothing").accessor<&haylen::audio::Analyzer::getMinDecibels, &haylen::audio::Analyzer::setMinDecibels>("minDecibels").accessor<&haylen::audio::Analyzer::getMaxDecibels, &haylen::audio::Analyzer::setMaxDecibels>("maxDecibels").property("attached", &attached<haylen::audio::Analyzer>).property("tail", &tail<haylen::audio::Analyzer>).meta("__eq", &lua::Userdata::equal<haylen::audio::Analyzer>).install();
}

} // namespace haylen::lua::audio
