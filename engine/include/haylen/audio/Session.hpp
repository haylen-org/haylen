#pragma once

#include <span>

#include "haylen/audio/SessionClient.hpp"
#include "haylen/platform/AudioSessionClient.hpp"

namespace haylen::audio {

// The rule that combines the requests of the owners of an app into the one audio session of the system, which `haylen.audio.Session` follows: recording wins over playing alone, the voice mode holds while any request asks for it, the strongest category wins, playback before solo ambient before ambient, the sound of other apps plays along only while every request accepts it, and the mixer yields to the strongest yield, a pause before a duck. The session of `haylen.json` is the request of the app, whose category and `mixWithOthers` it sets.
class Session final {
  public:
    using Request = SessionClient::Request;
    using State = platform::AudioSessionClient::State;
    using Category = platform::AudioSessionClient::Category;
    using Yield = SessionClient::Yield;

    // Throws `std::invalid_argument` for a request that mixes with other apps in a category other than playback, since ambient always mixes and solo ambient never does.
    static void require(const Request& request);

    // Whether the request lets the sound of other apps play along.
    [[nodiscard]] static bool mixes(const Request& request) noexcept;

    // The session of the requests, which is inactive and mixes with other apps without any.
    [[nodiscard]] static State combine(std::span<const Request> requests) noexcept;
    [[nodiscard]] static Yield combineYield(std::span<const Request> requests) noexcept;

    [[nodiscard]] static bool isSame(const State& first, const State& second) noexcept;
};

} // namespace haylen::audio
