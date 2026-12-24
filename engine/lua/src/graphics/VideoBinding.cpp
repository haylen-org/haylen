#include "graphics/VideoBinding.hpp"

#include <array>
#include <format>
#include <lua.hpp>
#include <optional>
#include <stdexcept>

#include <string>
#include <string_view>
#include <utility>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/graphics/VideoPlugin.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::graphics {

void VideoBinding::Release::disconnect() {
    if (const std::shared_ptr<haylen::graphics::Video> alive = video.lock()) {
        lua::Runtime::getEngine(main).getService<haylen::graphics::VideoPlugin>().release(*alive);
    }

    video.reset();
}

// Ties the video to its owner, which releases it when it ends, and tells the index of the owner on the stack, or 0 without one.
std::shared_ptr<haylen::graphics::Video> VideoBinding::create(lua_State* L, bool background, std::span<const std::string_view> extraFields, int& owner) {
    haylen::graphics::Video::Options options;
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kLoadOptions, extraFields});
    if (fields) {
        fields->read("bus", options.bus);
        fields->read("volume", options.volume);
        fields->read("muted", options.muted);
        fields->read("loop", options.loop);
        fields->read("rate", options.rate);
        fields->read("autoplay", options.autoplay);
        fields->read("processMode", options.processMode);
        fields->read("target", options.target);
    }

    owner = lua::Owners::pushOwner(L, fields);

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    haylen::graphics::VideoPlugin& videos = engine.getService<haylen::graphics::VideoPlugin>();
    std::shared_ptr<haylen::graphics::Video> video;
    if (lua::Userdata::test<haylen::graphics::VideoFile>(L, 1) != nullptr) {
        video = videos.create(engine, lua::Userdata::checkShared<haylen::graphics::VideoFile>(L, 1), options);
    } else if (background) {
        video = videos.create(engine, lua::Stack::read<std::string_view>(L, 1), options);
    } else {
        const auto path = lua::Stack::read<std::string>(L, 1);
        video = videos.create(engine, engine.getAssets().load<std::shared_ptr<haylen::graphics::VideoFile>>("video", path), options);
    }

    if (owner != 0) {
        lua::Owners::add(L, owner, std::make_shared<Release>(lua::Runtime::getMainThread(L), video));
    }

    return video;
}

// Returns a video that loads in the background, which reports `ready` or `error` once it opened.
int VideoBinding::load(lua_State* L) {
    int owner = 0;
    std::shared_ptr<haylen::graphics::Video> video = create(L, false, {}, owner);
    lua::Userdata::emplace<haylen::graphics::Video>(L, std::move(video));
    lua::Owners::hold(L, owner);
    return 1;
}

// Returns a promise that resolves with the video once it is ready, or rejects with the reason it failed. The owner and the cancellation release the video when they end first, and the promise rejects with the code `cancelled`.
int VideoBinding::loadAsync(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    int owner = 0;
    std::shared_ptr<haylen::graphics::Video> video = create(L, true, lua::Promise::kTieOptions, owner);
    const lua::Promise promise(engine);
    const std::weak_ptr<haylen::graphics::Video> weak = video;
    // clang-format off
    auto connections = std::make_shared<std::pair<haylen::core::Connection, haylen::core::Connection>>();
    connections->first = video->ready.connect([promise, weak, connections] {
        if (const std::shared_ptr<haylen::graphics::Video> alive = weak.lock()) {
            promise.resolveWith([alive](lua_State* state) { lua::Userdata::emplace<haylen::graphics::Video>(state, alive); });
        }

        connections->first.disconnect();
        connections->second.disconnect();
    });
    connections->second = video->failed.connect([promise, weak, connections](const std::string& message) {
        const std::shared_ptr<haylen::graphics::Video> refused = weak.lock();
        promise.reject(haylen::core::Failure{.code = std::string(refused != nullptr && refused->isUnsupported() ? "unsupported" : haylen::core::Failure::kFailed), .message = message});
        connections->first.disconnect();
        connections->second.disconnect();
    });
    // clang-format on
    promise.tie(L, 2, "video.loadAsync", [release = std::make_shared<Release>(lua::Runtime::getMainThread(L), weak)] { release->disconnect(); });
    promise.push(L);
    return 1;
}

int VideoBinding::play(lua_State* L) {
    lua::Userdata::check<haylen::graphics::Video>(L, 1).play();
    return 0;
}

int VideoBinding::pause(lua_State* L) {
    lua::Userdata::check<haylen::graphics::Video>(L, 1).pause();
    return 0;
}

int VideoBinding::seek(lua_State* L) {
    lua::Userdata::check<haylen::graphics::Video>(L, 1).seek(lua::Stack::read<double>(L, 2));
    return 0;
}

int VideoBinding::follow(lua_State* L) {
    lua::Userdata::check<haylen::graphics::Video>(L, 1).follow(lua::Stack::read<double>(L, 2));
    return 0;
}

int VideoBinding::release(lua_State* L) {
    lua::Runtime::getEngine(L).getService<haylen::graphics::VideoPlugin>().release(lua::Userdata::check<haylen::graphics::Video>(L, 1));
    return 0;
}

// Listens with `on(event, function, {owner})` to `ready`, `complete` and `error`, whose listener receives a table with the `message` and the `code`, `unsupported` where the platform has no decoder and `failed` otherwise. A listener with an owner ends with it, like the listeners of events and signals.
int VideoBinding::on(lua_State* L) {
    haylen::graphics::Video& video = lua::Userdata::check<haylen::graphics::Video>(L, 1);
    const auto name = lua::Stack::read<std::string_view>(L, 2);
    const std::optional<Event> event = haylen::core::EnumNames<Event>::fromName(name);
    if (!event) {
        throw std::runtime_error(std::format("The video has no event \"{}\". Its events are \"ready\", \"complete\" and \"error\".", name));
    }

    luaL_checktype(L, 3, LUA_TFUNCTION);
    const int owner = lua::Owners::pushOwner(L, lua::Options::find(L, 4, {kListenerOptions}));

    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime();
    auto function = std::make_shared<lua::Owners::Function>(L, 3, owner);
    lua_State* main = lua::Runtime::getMainThread(L);

    // clang-format off
    haylen::core::Connection connection;
    if (event == Event::Error) {
        connection = video.failed.connect([function, main, &video](const std::string& message) {
            lua::Runtime::runReporting(main, [&] {
                if (function->push(main)) {
                    lua_createtable(main, 0, 2);
                    lua::Stack::push(main, message);
                    lua_setfield(main, -2, "message");
                    lua::Stack::push(main, std::string_view(video.isUnsupported() ? "unsupported" : "failed"));
                    lua_setfield(main, -2, "code");
                    lua::Runtime::protectedCall(main, 1, 0);
                }
            });
        }, {.owner = lifetime});
    } else {
        haylen::core::Signal<>& signal = event == Event::Ready ? video.ready : video.ended;
        connection = signal.connect([function, main] {
            lua::Runtime::runReporting(main, [&] {
                if (function->push(main)) {
                    lua::Runtime::protectedCall(main, 0, 0);
                }
            });
        }, {.owner = lifetime});
    }
    // clang-format on
    lua::Owners::pushConnection(L, owner, std::move(connection));
    return 1;
}

int VideoBinding::getTexture(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Video>(L, 1).getTexture());
    return 1;
}

int VideoBinding::getWidth(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Video>(L, 1).getWidth());
    return 1;
}

int VideoBinding::getHeight(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Video>(L, 1).getHeight());
    return 1;
}

int VideoBinding::getDuration(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Video>(L, 1).getDuration());
    return 1;
}

int VideoBinding::getTime(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Video>(L, 1).getTime());
    return 1;
}

int VideoBinding::setTime(lua_State* L) {
    lua::Userdata::check<haylen::graphics::Video>(L, 1).seek(lua::Stack::read<double>(L, 3));
    return 0;
}

int VideoBinding::isPlaying(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Video>(L, 1).isPlaying());
    return 1;
}

int VideoBinding::isSeeking(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Video>(L, 1).isSeeking());
    return 1;
}

int VideoBinding::isCompleted(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Video>(L, 1).isEnded());
    return 1;
}

int VideoBinding::getState(lua_State* L) {
    lua::Stack::push(L, haylen::core::EnumNames<haylen::graphics::Video::State>::name(lua::Userdata::check<haylen::graphics::Video>(L, 1).getState()));
    return 1;
}

int VideoBinding::getError(lua_State* L) {
    const haylen::graphics::Video& video = lua::Userdata::check<haylen::graphics::Video>(L, 1);
    if (video.getError().empty()) {
        lua_pushnil(L);
    } else {
        lua::Stack::push(L, video.getError());
    }

    return 1;
}

int VideoBinding::getFrameCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Video>(L, 1).getFrameCount());
    return 1;
}

int VideoBinding::isLooping(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Video>(L, 1).isLooping());
    return 1;
}

int VideoBinding::setLoop(lua_State* L) {
    lua::Userdata::check<haylen::graphics::Video>(L, 1).setLoop(lua::Stack::read<bool>(L, 3));
    return 0;
}

int VideoBinding::getRate(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Video>(L, 1).getRate());
    return 1;
}

int VideoBinding::setRate(lua_State* L) {
    lua::Userdata::check<haylen::graphics::Video>(L, 1).setRate(lua::Stack::read<float>(L, 3));
    return 0;
}

int VideoBinding::getVolume(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Video>(L, 1).getVolume());
    return 1;
}

int VideoBinding::setVolume(lua_State* L) {
    lua::Userdata::check<haylen::graphics::Video>(L, 1).setVolume(lua::Stack::read<float>(L, 3));
    return 0;
}

int VideoBinding::isMuted(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Video>(L, 1).isMuted());
    return 1;
}

int VideoBinding::setMuted(lua_State* L) {
    lua::Userdata::check<haylen::graphics::Video>(L, 1).setMuted(lua::Stack::read<bool>(L, 3));
    return 0;
}

int VideoBinding::getFile(lua_State* L) {
    const std::shared_ptr<haylen::graphics::VideoFile>& file = lua::Userdata::check<haylen::graphics::Video>(L, 1).getFile();
    if (!file) {
        lua_pushnil(L);
        return 1;
    }

    pushFile(L, file);
    return 1;
}

int VideoBinding::getPath(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::VideoFile>(L, 1).getPath());
    return 1;
}

void VideoBinding::pushFile(lua_State* L, const std::shared_ptr<haylen::graphics::VideoFile>& file) {
    lua::Userdata::emplace<haylen::graphics::VideoFile>(L, file);
}

int VideoBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"load", &lua::Binding::native<&load>},
        {"loadAsync", &lua::Binding::native<&loadAsync>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void VideoBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<haylen::graphics::Video>(L)
        .function("play", &lua::Binding::native<&play>)
        .function("pause", &lua::Binding::native<&pause>)
        .function("seek", &lua::Binding::native<&seek>)
        .function("follow", &lua::Binding::native<&follow>)
        .function("release", &lua::Binding::native<&release>)
        .function("on", &lua::Binding::native<&on>)
        .property("texture", &lua::Binding::native<&getTexture>)
        .property("file", &lua::Binding::native<&getFile>)
        .property("width", &lua::Binding::native<&getWidth>)
        .property("height", &lua::Binding::native<&getHeight>)
        .property("duration", &lua::Binding::native<&getDuration>)
        .property("time", &lua::Binding::native<&getTime>, &lua::Binding::native<&setTime>)
        .property("playing", &lua::Binding::native<&isPlaying>)
        .property("seeking", &lua::Binding::native<&isSeeking>)
        .property("completed", &lua::Binding::native<&isCompleted>)
        .property("state", &lua::Binding::native<&getState>)
        .property("error", &lua::Binding::native<&getError>)
        .property("frameCount", &lua::Binding::native<&getFrameCount>)
        .property("loop", &lua::Binding::native<&isLooping>, &lua::Binding::native<&setLoop>)
        .property("rate", &lua::Binding::native<&getRate>, &lua::Binding::native<&setRate>)
        .property("volume", &lua::Binding::native<&getVolume>, &lua::Binding::native<&setVolume>)
        .property("muted", &lua::Binding::native<&isMuted>, &lua::Binding::native<&setMuted>)
        .meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::graphics::Video>>)
        .install();
    lua::ClassBuilder<haylen::graphics::VideoFile>(L)
        .property("path", &lua::Binding::native<&getPath>)
        .meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::graphics::VideoFile>>)
        .install();
    // clang-format on
    lua::Binding::preload(L, "haylen.video", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::graphics
