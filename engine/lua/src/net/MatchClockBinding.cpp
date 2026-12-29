#include "net/MatchClockBinding.hpp"

#include <array>
#include <cstdint>
#include <optional>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "net/Failures.hpp"

namespace haylen::lua::net {

// Makes a clock with `newMatchClock({stepRate = steps, maxSteps = steps, maxSpeedChange = share, settleTime = seconds, maxDrift = seconds, lead = steps, minInputDelay = steps, maxInputDelay = steps, maxInputRise = steps, calmTime = seconds, viewMargin = steps, minViewDelay = steps, maxViewDelay = steps, samples = count})`.
int MatchClockBinding::newMatchClock(lua_State* L) {
    haylen::net::MatchClock::Options options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kOptions})) {
        fields->read("stepRate", options.stepRate);
        fields->read("maxSteps", options.maxSteps);
        fields->read("maxSpeedChange", options.maxSpeedChange);
        fields->read("settleTime", options.settleTime);
        fields->read("maxDrift", options.maxDrift);
        fields->read("lead", options.lead);
        fields->read("minInputDelay", options.minInputDelay);
        fields->read("maxInputDelay", options.maxInputDelay);
        fields->read("maxInputRise", options.maxInputRise);
        fields->read("calmTime", options.calmTime);
        fields->read("viewMargin", options.viewMargin);
        fields->read("minViewDelay", options.minViewDelay);
        fields->read("maxViewDelay", options.maxViewDelay);
        fields->read("samples", options.samples);
    }

    lua::Userdata::emplace<haylen::net::MatchClock>(L, options);
    return 1;
}

int MatchClockBinding::advance(lua_State* L) {
    haylen::net::MatchClock& clock = lua::Userdata::check<haylen::net::MatchClock>(L, 1);
    lua::Stack::push(L, clock.advance(lua::Stack::read<double>(L, 2)));
    return 1;
}

int MatchClockBinding::addSample(lua_State* L) {
    haylen::net::MatchClock& clock = lua::Userdata::check<haylen::net::MatchClock>(L, 1);
    clock.addSample(lua::Stack::read<double>(L, 2), lua::Stack::read<double>(L, 3));
    return 0;
}

int MatchClockBinding::addArrival(lua_State* L) {
    lua::Userdata::check<haylen::net::MatchClock>(L, 1).addArrival(lua::Stack::read<std::int64_t>(L, 2));
    return 0;
}

int MatchClockBinding::getTime(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::MatchClock>(L, 1).getTime());
    return 1;
}

int MatchClockBinding::getStep(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::MatchClock>(L, 1).getStep());
    return 1;
}

int MatchClockBinding::getAlpha(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::MatchClock>(L, 1).getAlpha());
    return 1;
}

int MatchClockBinding::getPreciseStep(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::MatchClock>(L, 1).getPreciseStep());
    return 1;
}

int MatchClockBinding::getSpeed(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::MatchClock>(L, 1).getSpeed());
    return 1;
}

int MatchClockBinding::isSynced(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::MatchClock>(L, 1).isSynced());
    return 1;
}

int MatchClockBinding::getRoundTrip(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::MatchClock>(L, 1).getRoundTrip());
    return 1;
}

int MatchClockBinding::getJitter(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::MatchClock>(L, 1).getJitter());
    return 1;
}

int MatchClockBinding::getInputDelay(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::MatchClock>(L, 1).getInputDelay());
    return 1;
}

int MatchClockBinding::getInputRise(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::MatchClock>(L, 1).getInputRise());
    return 1;
}

int MatchClockBinding::getInputStep(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::MatchClock>(L, 1).getInputStep());
    return 1;
}

int MatchClockBinding::getViewStep(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::MatchClock>(L, 1).getViewStep());
    return 1;
}

int MatchClockBinding::getViewDelay(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::MatchClock>(L, 1).getViewDelay());
    return 1;
}

int MatchClockBinding::getResyncCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::MatchClock>(L, 1).getResyncCount());
    return 1;
}

int MatchClockBinding::getStepRate(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::MatchClock>(L, 1).getStepRate());
    return 1;
}

void MatchClockBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newMatchClock", &lua::Binding::native<&Failures::coded<&newMatchClock>>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void MatchClockBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::net::MatchClock>(L).function("advance", &lua::Binding::native<&Failures::coded<&advance>>).function("addSample", &lua::Binding::native<&Failures::coded<&addSample>>).function("addArrival", &lua::Binding::native<&Failures::coded<&addArrival>>).property("time", &lua::Binding::native<&Failures::coded<&getTime>>).property("step", &lua::Binding::native<&Failures::coded<&getStep>>).property("alpha", &lua::Binding::native<&Failures::coded<&getAlpha>>).property("preciseStep", &lua::Binding::native<&Failures::coded<&getPreciseStep>>).property("speed", &lua::Binding::native<&Failures::coded<&getSpeed>>).property("synced", &lua::Binding::native<&Failures::coded<&isSynced>>).property("roundTrip", &lua::Binding::native<&Failures::coded<&getRoundTrip>>).property("jitter", &lua::Binding::native<&Failures::coded<&getJitter>>).property("inputDelay", &lua::Binding::native<&Failures::coded<&getInputDelay>>).property("inputRise", &lua::Binding::native<&Failures::coded<&getInputRise>>).property("inputStep", &lua::Binding::native<&Failures::coded<&getInputStep>>).property("viewStep", &lua::Binding::native<&Failures::coded<&getViewStep>>).property("viewDelay", &lua::Binding::native<&Failures::coded<&getViewDelay>>).property("resyncCount", &lua::Binding::native<&Failures::coded<&getResyncCount>>).property("stepRate", &lua::Binding::native<&Failures::coded<&getStepRate>>).install();
}

} // namespace haylen::lua::net
