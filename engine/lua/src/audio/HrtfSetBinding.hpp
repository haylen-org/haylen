#pragma once

#include <array>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/audio/HrtfSet.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<const haylen::audio::HrtfSet> {
    static constexpr const char* kName = "haylen.HrtfSet";
    using Storage = std::shared_ptr<const haylen::audio::HrtfSet>;
};

} // namespace haylen::lua

namespace haylen::lua::audio {

// Installs `audio.newHrtfSet`, `audio.setHrtfSet` and `audio.hrtfSet` with the `HrtfSet` class, the responses of the ears of a head that the binaural voices play on headphones.
class HrtfSetBinding final {
  public:
    static void install(lua_State* L);

    // Makes a set with `audio.newHrtfSet({sampleRate, responses})`, where each response is `{azimuth, elevation, left, right}` with the samples of each ear in a list or a float buffer, at the sample rate of the audio by default.
    static int newHrtfSet(lua_State* L);

    // Gives the binaural voices a set with `audio.setHrtfSet(set)`, or the head that the engine generates with `audio.setHrtfSet(nil)`.
    static int setHrtfSet(lua_State* L);

    // Returns the set that the binaural voices play, or nil while they play the generated head.
    static int hrtfSet(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 2> kSetFields{"sampleRate", "responses"};
    static constexpr std::array<std::string_view, 4> kResponseFields{"azimuth", "elevation", "left", "right"};

    [[nodiscard]] static haylen::audio::HrtfSet::Response readResponse(lua_State* L, int index);
    static void readEar(lua_State* L, const lua::Options& fields, const char* field, std::string_view what, std::vector<float>& samples);
    static int getSampleRate(lua_State* L);
    static int getLength(lua_State* L);
    static int getResponseCount(lua_State* L);
    static int equal(lua_State* L);
    [[nodiscard]] static haylen::audio::MixerClient getClient(lua_State* L);
};

} // namespace haylen::lua::audio
