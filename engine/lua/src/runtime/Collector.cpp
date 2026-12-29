#include "runtime/Collector.hpp"

#include <lua.hpp>

#include <algorithm>

#include "haylen/debug/ObjectCounter.hpp"

namespace haylen::lua {

Collector::Collector(lua_State* L) : state(L) {
    lua_gc(state, LUA_GCINC);
    lua_gc(state, LUA_GCPARAM, LUA_GCPPAUSE, kAutomaticPause);
    finishCycle();
}

void Collector::step(Duration left) {
    if (lua_gc(state, LUA_GCISRUNNING) == 0) {
        return;
    }

    const std::int64_t heap = countHeap(state);
    if (!running && !isDue(heap)) {
        return;
    }

    running = true;
    const Duration bound = getBound(left, getPressure(heap));
    const auto start = std::chrono::steady_clock::now();
    do {
        if (lua_gc(state, LUA_GCSTEP, 0) == 1) {
            finishCycle();
            return;
        }
    } while (std::chrono::steady_clock::now() - start < bound);
}

void Collector::collect() {
    if (lua_gc(state, LUA_GCISRUNNING) == 0) {
        return;
    }

    lua_gc(state, LUA_GCCOLLECT);
    finishCycle();
}

Collector::Duration Collector::getBound(Duration left, double pressure) noexcept {
    const Duration calm = std::clamp(left * kShareOfLeft, kLeastStep, kCalmStep);
    return calm + (kMostStep - calm) * std::clamp(pressure, 0.0, 1.0);
}

std::int64_t Collector::countHeap(lua_State* L) {
    return static_cast<std::int64_t>(lua_gc(L, LUA_GCCOUNT)) * 1024 + lua_gc(L, LUA_GCCOUNTB);
}

double Collector::getPressure(std::int64_t heap) const noexcept {
    const double grown = static_cast<double>(heap - keptHeap) / static_cast<double>(std::max<std::int64_t>(keptHeap, 1));
    return (grown - kGrowth) / (kMostGrowth - kGrowth);
}

bool Collector::isDue(std::int64_t heap) const noexcept {
    const auto nativeGrowth = std::max(kNativeGrowth, static_cast<std::int64_t>(static_cast<double>(keptNative) * kNativeShare));
    const bool heapGrew = static_cast<double>(heap - keptHeap) >= static_cast<double>(keptHeap) * kGrowth;
    return heapGrew || haylen::debug::ObjectCounter::getTotalBytes() - keptNative >= nativeGrowth;
}

void Collector::finishCycle() {
    running = false;
    keptHeap = countHeap(state);
    keptNative = haylen::debug::ObjectCounter::getTotalBytes();
}

} // namespace haylen::lua
