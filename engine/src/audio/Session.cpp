#include "haylen/audio/Session.hpp"

#include <algorithm>
#include <stdexcept>

namespace haylen::audio {

void Session::require(const Request& request) {
    if (request.mixWithOthers && request.category != Category::Playback) {
        throw std::invalid_argument("A request of the audio session mixes with other apps only in the category \"playback\", since \"ambient\" always mixes and \"soloAmbient\" never does.");
    }
}

bool Session::mixes(const Request& request) noexcept {
    switch (request.category) {
    case Category::Ambient:
        return true;
    case Category::SoloAmbient:
        return false;
    case Category::Playback:
        return request.mixWithOthers;
    }

    return false;
}

Session::State Session::combine(std::span<const Request> requests) noexcept {
    State state{.active = !requests.empty(), .category = Category::Ambient, .record = false, .voice = false, .mixWithOthers = true};
    for (const Request& request : requests) {
        state.category = std::max(state.category, request.category);
        state.record = state.record || request.record;
        state.voice = state.voice || request.voice;
        state.mixWithOthers = state.mixWithOthers && mixes(request);
    }

    return state;
}

Session::Yield Session::combineYield(std::span<const Request> requests) noexcept {
    Yield yield = Yield::None;
    for (const Request& request : requests) {
        yield = std::max(yield, request.yield);
    }

    return yield;
}

bool Session::isSame(const State& first, const State& second) noexcept {
    return first.active == second.active && first.category == second.category && first.record == second.record && first.voice == second.voice && first.mixWithOthers == second.mixWithOthers;
}

} // namespace haylen::audio
