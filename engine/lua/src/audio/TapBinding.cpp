#include "audio/TapBinding.hpp"

#include <lua.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

#include "audio/AudioBus.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::lua::audio {

TapBinding::AudioTap::~AudioTap() {
    close();
}

bool TapBinding::AudioTap::isOpen() const noexcept {
    return client.isPresent() && client.isOpen();
}

const haylen::audio::TapClient* TapBinding::AudioTap::findClient() const noexcept {
    return client.isPresent() ? &client : nullptr;
}

void TapBinding::AudioTap::close() noexcept {
    if (client.isPresent()) {
        std::exchange(client, haylen::audio::TapClient()).release();
    }
}

void TapBinding::OwnerLink::disconnect() {
    if (const std::shared_ptr<AudioTap> locked = tap.lock()) {
        locked->close();
    }

    tap.reset();
}

bool TapBinding::OwnerLink::isConnected() const noexcept {
    const std::shared_ptr<AudioTap> locked = tap.lock();
    return locked && locked->isOpen();
}

// The tap goes through the service of the contract, so a plugin that provides the mixer of the app feeds it.
int TapBinding::openTap(lua_State* L) {
    float seconds = kDefaultSeconds;
    AudioBus bus;
    const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kTapFields});
    if (fields) {
        fields->read("seconds", seconds);
        fields->read("bus", bus);
    }

    if (!(seconds > 0.0F && seconds <= kMaxSeconds)) {
        throw std::invalid_argument("A tap of the audio holds more than 0 and at most 60 seconds of mix between two reads.");
    }

    const int owner = lua::Owners::pushOwner(L, fields);

    const auto mixer = lua::Runtime::getEngine(L).findClient<haylen::audio::MixerClient>();
    const auto frames = static_cast<std::uint32_t>(std::ceil(static_cast<double>(seconds) * static_cast<double>(mixer.getFormat().sampleRate)));
    const haylen::audio::TapClient client = mixer.openTap({.capacityFrames = frames, .bus = bus.handle});
    auto tap = std::make_shared<AudioTap>(client, client.getFormat());
    if (owner != 0) {
        lua::Owners::add(L, owner, std::make_shared<OwnerLink>(tap));
    }

    lua::Userdata::emplace<AudioTap>(L, std::move(tap));
    lua::Owners::hold(L, owner);
    return 1;
}

// Moves the frames that arrived into a float buffer of `haylen.collections` with `read(buffer)`, interleaved from the first value, as many as fit, and returns how many values it wrote, or returns them as a string of float samples, the raw samples that `audio.newSound` takes, with `read()`.
int TapBinding::read(lua_State* L) {
    const AudioTap& tap = lua::Userdata::check<AudioTap>(L, 1);
    const haylen::audio::TapClient* client = tap.findClient();
    const std::size_t channels = tap.getFormat().channels;
    if (!lua_isnoneornil(L, 2)) {
        const haylen::core::FloatBuffer& buffer = lua::Userdata::check<haylen::core::FloatBuffer>(L, 2);
        const std::uint64_t frames = client != nullptr ? client->read(buffer.getView().handle()) : 0;
        lua::Stack::push(L, frames * channels);
        return 1;
    }

    // The frames that wait now are the frames of this read, and the ones that arrive meanwhile wait for the next one.
    const std::uint64_t waiting = client != nullptr ? client->getAvailableFrames() : 0;
    const std::size_t bytes = static_cast<std::size_t>(waiting) * channels * sizeof(float);
    luaL_Buffer buffer;
    char* target = luaL_buffinitsize(L, &buffer, bytes);
    std::uint64_t frames = 0;
    if (client != nullptr) {
        const varn::dataview::DataView view = varn::dataview::DataView::wrap(target, bytes, {});
        frames = client->read(view.handle());
    }

    luaL_pushresultsize(&buffer, static_cast<std::size_t>(frames) * channels * sizeof(float));
    return 1;
}

int TapBinding::close(lua_State* L) {
    lua::Userdata::check<AudioTap>(L, 1).close();
    return 0;
}

// A tap that the script closed holds no frames, counts no drops and keeps the format it had.
int TapBinding::getAvailable(lua_State* L) {
    const haylen::audio::TapClient* client = lua::Userdata::check<AudioTap>(L, 1).findClient();
    lua::Stack::push(L, client != nullptr ? client->getAvailableFrames() : 0);
    return 1;
}

int TapBinding::getDropped(lua_State* L) {
    const haylen::audio::TapClient* client = lua::Userdata::check<AudioTap>(L, 1).findClient();
    lua::Stack::push(L, client != nullptr ? client->getDroppedFrames() : 0);
    return 1;
}

int TapBinding::getSampleRate(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<AudioTap>(L, 1).getFormat().sampleRate);
    return 1;
}

int TapBinding::getChannels(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<AudioTap>(L, 1).getFormat().channels);
    return 1;
}

int TapBinding::isClosed(lua_State* L) {
    lua::Stack::push(L, !lua::Userdata::check<AudioTap>(L, 1).isOpen());
    return 1;
}

void TapBinding::install(lua_State* L) {
    lua::ClassBuilder<AudioTap>(L).function("read", &lua::Binding::native<&read>).function("close", &lua::Binding::native<&close>).property("available", &lua::Binding::native<&getAvailable>).property("dropped", &lua::Binding::native<&getDropped>).property("sampleRate", &lua::Binding::native<&getSampleRate>).property("channels", &lua::Binding::native<&getChannels>).property("closed", &lua::Binding::native<&isClosed>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<AudioTap>>).install();
}

} // namespace haylen::lua::audio
