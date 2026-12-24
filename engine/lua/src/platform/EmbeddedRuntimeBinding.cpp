#include "platform/EmbeddedRuntimeBinding.hpp"

#include <lua.hpp>

#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "graphics/ImageBinding.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/debug/Console.hpp"
#include "haylen/debug/ObjectAccount.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/platform/EmbeddedHostPlugin.hpp"
#include "haylen/platform/EmbeddedRecording.hpp"
#include "haylen/platform/EmbeddedRuntimesPlugin.hpp"
#include "platform/EmbeddedRecordingBinding.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::platform {

using haylen::platform::EmbeddedRuntime;

void EmbeddedRuntimeBinding::Release::disconnect() {
    if (const std::shared_ptr<EmbeddedRuntime> alive = runtime.lock()) {
        alive->destroy();
    }

    runtime.reset();
}

// Makes an embedded app with `embedded.newRuntime(path, {width, height, density, safeArea, arguments, nativeAccess, executionBudget, memoryBudget, bus, developmentServer, console, owner})` from the folder or zip file at a path of the file system, which it opens at once and starts with `start`. The app reaches native code only when the option `nativeAccess` asks for it and the app that runs it reaches native code itself, plays in development with a session of its own when `developmentServer` names the address of a development server, and its owner destroys it when it ends.
int EmbeddedRuntimeBinding::newRuntime(lua_State* L) {
    const std::filesystem::path path(lua::Stack::read<std::string_view>(L, 1));
    EmbeddedRuntime::Options options;
    std::optional<double> seconds;
    std::optional<double> megabytes;
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kRuntimeOptions});
    if (fields) {
        fields->read("width", options.size.x);
        fields->read("height", options.size.y);
        fields->read("density", options.density);
        fields->read("safeArea", options.safeArea);
        fields->read("arguments", options.arguments);
        fields->read("nativeAccess", options.nativeAccess);
        fields->read("executionBudget", seconds);
        fields->read("memoryBudget", megabytes);
        fields->read("bus", options.bus);
        fields->read("developmentServer", options.developmentServer);
        fields->read("console", options.console);
    }

    if (seconds) {
        options.budget.time = std::chrono::milliseconds(std::llround(*seconds * 1000.0));
    }

    if (megabytes) {
        options.budget.memory = static_cast<std::uint64_t>(std::llround(*megabytes * 1024.0 * 1024.0));
    }

    const int owner = lua::Owners::pushOwner(L, fields);

    std::error_code error;
    if (!std::filesystem::exists(path, error)) {
        throw std::invalid_argument("No app package is at \"" + path.string() + "\". Name a folder or a zip file that holds \"haylen.json\".");
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    options.package = haylen::io::Package::open(path);
    std::shared_ptr<EmbeddedRuntime> runtime = engine.getService<haylen::platform::EmbeddedRuntimesPlugin>().create(std::move(options));
    if (owner != 0) {
        lua::Owners::add(L, owner, std::make_shared<Release>(runtime));
    }

    lua::Userdata::emplace<EmbeddedRuntime>(L, std::move(runtime));
    lua::Owners::hold(L, owner);
    return 1;
}

// Returns whether another app runs this app inside it.
int EmbeddedRuntimeBinding::hosted(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).findService<haylen::platform::EmbeddedHostPlugin>() != nullptr);
    return 1;
}

// Sends the app that runs this app a message with `embedded.send(name, data)`, whose data is any value that JSON holds.
int EmbeddedRuntimeBinding::sendToHost(lua_State* L) {
    haylen::platform::EmbeddedHostPlugin* host = lua::Runtime::getEngine(L).findService<haylen::platform::EmbeddedHostPlugin>();
    if (host == nullptr) {
        throw std::runtime_error("No other app runs this app inside it, so \"embedded.send\" has no app to send to. Check \"embedded.hosted()\" first.");
    }

    const auto name = lua::Stack::read<std::string_view>(L, 1);
    host->send(name, lua::JsonConverter::read(L, 2));
    return 0;
}

// Listens with `embedded.on('message', function(name, data), {owner})` to the messages of the app that runs this app, and hears none while no app does.
int EmbeddedRuntimeBinding::onHost(lua_State* L) {
    const auto name = lua::Stack::read<std::string_view>(L, 1);
    if (!haylen::core::EnumNames<HostEvent>::fromName(name)) {
        throw std::runtime_error(std::format("The module \"haylen.embedded\" has no event \"{}\". Its event is \"message\".", name));
    }

    const lua::Owners::Listener listener = lua::Owners::readListener(L, 2, 3);
    haylen::core::Connection connection;
    if (haylen::platform::EmbeddedHostPlugin* host = lua::Runtime::getEngine(L).findService<haylen::platform::EmbeddedHostPlugin>()) {
        lua_State* main = lua::Runtime::getMainThread(L);
        // clang-format off
        connection = host->messageReceived.connect([function = listener.function, main](std::string_view message, const haylen::core::Json& data) {
            lua::Runtime::runReporting(main, [&] {
                if (function->push(main)) {
                    pushMessage(main, message, data);
                    lua::Runtime::protectedCall(main, 2, 0);
                }
            });
        }, {.owner = listener.lifetime});
        // clang-format on
    }

    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

int EmbeddedRuntimeBinding::start(lua_State* L) {
    lua::Userdata::check<EmbeddedRuntime>(L, 1).start();
    return 0;
}

int EmbeddedRuntimeBinding::stop(lua_State* L) {
    lua::Userdata::check<EmbeddedRuntime>(L, 1).stop();
    return 0;
}

int EmbeddedRuntimeBinding::restart(lua_State* L) {
    lua::Userdata::check<EmbeddedRuntime>(L, 1).restart();
    return 0;
}

int EmbeddedRuntimeBinding::pause(lua_State* L) {
    lua::Userdata::check<EmbeddedRuntime>(L, 1).setPaused(true);
    return 0;
}

int EmbeddedRuntimeBinding::resume(lua_State* L) {
    lua::Userdata::check<EmbeddedRuntime>(L, 1).setPaused(false);
    return 0;
}

int EmbeddedRuntimeBinding::destroy(lua_State* L) {
    lua::Userdata::check<EmbeddedRuntime>(L, 1).destroy();
    return 0;
}

// Gives the app a new surface with `runtime:resize(width, height, {density, safeArea})`, which keeps the density and the safe area that the options leave out.
int EmbeddedRuntimeBinding::resize(lua_State* L) {
    EmbeddedRuntime& runtime = lua::Userdata::check<EmbeddedRuntime>(L, 1);
    const haylen::math::Vec2 size{lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)};
    float value = runtime.getDensity();
    haylen::math::Insets area = runtime.getSafeArea();
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 4, {kResizeOptions})) {
        fields->read("density", value);
        fields->read("safeArea", area);
    }

    runtime.resize(size, value, area);
    return 0;
}

// Sends the app a message with `runtime:send(name, data)`, which it hears through `embedded.on('message', ...)`.
int EmbeddedRuntimeBinding::send(lua_State* L) {
    EmbeddedRuntime& runtime = lua::Userdata::check<EmbeddedRuntime>(L, 1);
    const auto name = lua::Stack::read<std::string_view>(L, 2);
    runtime.send(name, lua::JsonConverter::read(L, 3));
    return 0;
}

// Reads the last frame of the app with `runtime:captureAsync({owner, cancel})`, which returns a promise of an image.
int EmbeddedRuntimeBinding::capture(lua_State* L) {
    EmbeddedRuntime& runtime = lua::Userdata::check<EmbeddedRuntime>(L, 1);
    lua::Promise::checkOptions(L, 2);

    const lua::Promise promise(lua::Runtime::getEngine(L));
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    runtime.capture(lua::graphics::ImageBinding::settle(promise), cancellation->getLifetime());
    promise.tie(L, 2, "runtime:captureAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

int EmbeddedRuntimeBinding::startRecording(lua_State* L) {
    lua::Userdata::check<EmbeddedRuntime>(L, 1).startRecording();
    return 0;
}

int EmbeddedRuntimeBinding::stopRecording(lua_State* L) {
    lua::Userdata::emplace<haylen::platform::EmbeddedRecording>(L, lua::Userdata::check<EmbeddedRuntime>(L, 1).stopRecording());
    return 1;
}

// Plays a recording with `runtime:playAsync(recording, {capture, owner, cancel})`, which returns a promise that resolves once its last frame played, with an image of that frame when `capture` asks for it, and rejects with `cancelled` when anything stopped it before. The playback keeps the embedded app alive, so its promise always settles.
int EmbeddedRuntimeBinding::playAsync(lua_State* L) {
    const std::shared_ptr<EmbeddedRuntime> runtime = lua::Userdata::checkShared<EmbeddedRuntime>(L, 1);
    const std::shared_ptr<haylen::platform::EmbeddedRecording> recording = lua::Userdata::checkShared<haylen::platform::EmbeddedRecording>(L, 2);
    bool capture = false;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kPlayOptions, lua::Promise::kTieOptions})) {
        fields->read("capture", capture);
    }

    const lua::Promise promise(lua::Runtime::getEngine(L));
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // The callback runs in the frame of the app that played the last one, before the app goes on, so the image shows exactly that frame.
    // clang-format off
    runtime->play(recording, [promise, runtime, capture, owner = cancellation->getLifetime()](bool completed) {
        if (completed && capture && runtime->isDestroyed()) {
            promise.rejectHandled(haylen::core::Failure{.code = "cancelled", .message = "The embedded app was destroyed before the image of its last recorded frame was read.", .data = nullptr});
        } else if (completed && capture) {
            runtime->capture(lua::graphics::ImageBinding::settle(promise), owner);
        } else if (completed) {
            promise.resolve(true);
        } else {
            promise.rejectHandled(haylen::core::Failure{.code = "cancelled", .message = "The embedded app stopped playing the recording before its last frame.", .data = nullptr});
        }
    }, cancellation->getLifetime());
    // clang-format on
    promise.tie(L, 3, "runtime:playAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

int EmbeddedRuntimeBinding::stopPlaying(lua_State* L) {
    lua::Userdata::check<EmbeddedRuntime>(L, 1).stopPlaying();
    return 0;
}

// Runs a line on the console of the app with `runtime:runCommandAsync(line, {owner, cancel})`, which returns a promise of a table with `ok` and the `output`.
int EmbeddedRuntimeBinding::runCommandAsync(lua_State* L) {
    const std::shared_ptr<EmbeddedRuntime> runtime = lua::Userdata::checkShared<EmbeddedRuntime>(L, 1);
    auto line = lua::Stack::read<std::string>(L, 2);
    lua::Promise::checkOptions(L, 3);

    const lua::Promise promise(lua::Runtime::getEngine(L));
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    runtime->runCommand(std::move(line), [promise, runtime](const haylen::debug::Console::Result& result) {
        promise.resolve({{"ok", result.ok}, {"output", result.output}});
    }, cancellation->getLifetime());
    // clang-format on
    promise.tie(L, 3, "runtime:runCommandAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

// Listens with `runtime:on(event, function, {owner})` to `log`, `error`, `status`, `message`, `window` and `quit`, as the reference of `haylen.embedded` describes.
int EmbeddedRuntimeBinding::on(lua_State* L) {
    EmbeddedRuntime& runtime = lua::Userdata::check<EmbeddedRuntime>(L, 1);
    const auto name = lua::Stack::read<std::string_view>(L, 2);
    const std::optional<Event> event = haylen::core::EnumNames<Event>::fromName(name);
    if (!event) {
        throw std::runtime_error(std::format("The embedded app has no event \"{}\". Its events are \"log\", \"error\", \"status\", \"message\", \"window\" and \"quit\".", name));
    }

    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4);
    lua_State* main = lua::Runtime::getMainThread(L);
    const std::shared_ptr<lua::Owners::Function>& function = listener.function;

    // clang-format off
    haylen::core::Connection connection;
    if (event == Event::Log) {
        connection = runtime.logged.connect([function, main](const EmbeddedRuntime::LogLine& line) {
            lua::Runtime::runReporting(main, [&] {
                if (function->push(main)) {
                    pushLine(main, line);
                    lua::Runtime::protectedCall(main, 1, 0);
                }
            });
        }, {.owner = listener.lifetime});
    } else if (event == Event::Error) {
        connection = runtime.failed.connect([function, main](const haylen::core::AppError& error, std::string_view phase) {
            lua::Runtime::runReporting(main, [&] {
                if (function->push(main)) {
                    pushError(main, error, phase);
                    lua::Runtime::protectedCall(main, 1, 0);
                }
            });
        }, {.owner = listener.lifetime});
    } else if (event == Event::Status) {
        connection = runtime.statusChanged.connect([function, main](EmbeddedRuntime::Status value) {
            lua::Runtime::runReporting(main, [&] {
                if (function->push(main)) {
                    lua::Stack::push(main, value);
                    lua::Runtime::protectedCall(main, 1, 0);
                }
            });
        }, {.owner = listener.lifetime});
    } else if (event == Event::Message) {
        connection = runtime.messageReceived.connect([function, main](std::string_view message, const haylen::core::Json& data) {
            lua::Runtime::runReporting(main, [&] {
                if (function->push(main)) {
                    pushMessage(main, message, data);
                    lua::Runtime::protectedCall(main, 2, 0);
                }
            });
        }, {.owner = listener.lifetime});
    } else if (event == Event::Window) {
        connection = runtime.windowRequested.connect([function, main](const EmbeddedRuntime::WindowRequests& requests) {
            lua::Runtime::runReporting(main, [&] {
                if (function->push(main)) {
                    pushRequests(main, requests);
                    lua::Runtime::protectedCall(main, 1, 0);
                }
            });
        }, {.owner = listener.lifetime});
    } else {
        connection = runtime.quit.connect([function, main](std::uint8_t value) {
            lua::Runtime::runReporting(main, [&] {
                if (function->push(main)) {
                    lua_pushinteger(main, value);
                    lua::Runtime::protectedCall(main, 1, 0);
                }
            });
        }, {.owner = listener.lifetime});
    }
    // clang-format on
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

int EmbeddedRuntimeBinding::id(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<EmbeddedRuntime>(L, 1).getId()));
    return 1;
}

int EmbeddedRuntimeBinding::focused(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<EmbeddedRuntime>(L, 1).isFocused());
    return 1;
}

int EmbeddedRuntimeBinding::status(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<EmbeddedRuntime>(L, 1).getStatus());
    return 1;
}

int EmbeddedRuntimeBinding::destroyed(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<EmbeddedRuntime>(L, 1).isDestroyed());
    return 1;
}

// The texture is `nil` once the app was destroyed.
int EmbeddedRuntimeBinding::texture(lua_State* L) {
    const EmbeddedRuntime& runtime = lua::Userdata::check<EmbeddedRuntime>(L, 1);
    if (runtime.isDestroyed()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, runtime.getTexture());
    return 1;
}

int EmbeddedRuntimeBinding::width(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<EmbeddedRuntime>(L, 1).getSize().x);
    return 1;
}

int EmbeddedRuntimeBinding::height(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<EmbeddedRuntime>(L, 1).getSize().y);
    return 1;
}

int EmbeddedRuntimeBinding::density(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<EmbeddedRuntime>(L, 1).getDensity());
    return 1;
}

int EmbeddedRuntimeBinding::safeArea(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<EmbeddedRuntime>(L, 1).getSafeArea());
    return 1;
}

int EmbeddedRuntimeBinding::exitStatus(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<EmbeddedRuntime>(L, 1).getExitStatus());
    return 1;
}

int EmbeddedRuntimeBinding::title(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<EmbeddedRuntime>(L, 1).getWindowRequests().title);
    return 1;
}

int EmbeddedRuntimeBinding::fullscreen(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<EmbeddedRuntime>(L, 1).getWindowRequests().fullscreen);
    return 1;
}

int EmbeddedRuntimeBinding::cursor(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<EmbeddedRuntime>(L, 1).getWindowRequests().cursor);
    return 1;
}

int EmbeddedRuntimeBinding::mouseMode(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<EmbeddedRuntime>(L, 1).getWindowRequests().mouseMode);
    return 1;
}

int EmbeddedRuntimeBinding::orientation(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<EmbeddedRuntime>(L, 1).getWindowRequests().orientation);
    return 1;
}

int EmbeddedRuntimeBinding::recording(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<EmbeddedRuntime>(L, 1).isRecording());
    return 1;
}

int EmbeddedRuntimeBinding::playing(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<EmbeddedRuntime>(L, 1).isPlaying());
    return 1;
}

// The objects that the last run left behind as a list of `{name, count, bytes}`.
int EmbeddedRuntimeBinding::leaks(lua_State* L) {
    const std::vector<haylen::debug::ObjectAccount::Entry>& left = lua::Userdata::check<EmbeddedRuntime>(L, 1).getLeaks();
    lua_createtable(L, static_cast<int>(left.size()), 0);
    for (std::size_t index = 0; index < left.size(); ++index) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, left[index].name);
        lua_setfield(L, -2, "name");
        lua_pushinteger(L, static_cast<lua_Integer>(left[index].count));
        lua_setfield(L, -2, "count");
        lua_pushinteger(L, left[index].bytes);
        lua_setfield(L, -2, "bytes");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

void EmbeddedRuntimeBinding::pushLine(lua_State* L, const EmbeddedRuntime::LogLine& line) {
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, line.level);
    lua_setfield(L, -2, "level");
    lua::Stack::push(L, line.text);
    lua_setfield(L, -2, "text");
}

// The report of an error has the fields of the event `appErrorRaised` of the app that raised it.
void EmbeddedRuntimeBinding::pushError(lua_State* L, const haylen::core::AppError& error, std::string_view phase) {
    lua_createtable(L, 0, 7);
    lua::Stack::push(L, error.getCode());
    lua_setfield(L, -2, "code");
    lua::Stack::push(L, phase);
    lua_setfield(L, -2, "phase");
    lua::Stack::push(L, error.getMessage());
    lua_setfield(L, -2, "message");
    lua::Stack::push(L, error.getFile());
    lua_setfield(L, -2, "file");
    lua_pushinteger(L, error.getLine());
    lua_setfield(L, -2, "line");
    lua::Stack::push(L, error.getTraceback());
    lua_setfield(L, -2, "traceback");

    const std::vector<haylen::core::AppError::Frame>& frames = error.getFrames();
    lua_createtable(L, static_cast<int>(frames.size()), 0);
    for (std::size_t index = 0; index < frames.size(); ++index) {
        const haylen::core::AppError::Frame& frame = frames[index];
        lua_createtable(L, 0, 4);
        lua::Stack::push(L, frame.source);
        lua_setfield(L, -2, "source");
        lua_pushinteger(L, frame.line);
        lua_setfield(L, -2, "line");
        lua::Stack::push(L, frame.function);
        lua_setfield(L, -2, "function");
        lua::Stack::push(L, frame.kind);
        lua_setfield(L, -2, "kind");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "frames");
}

void EmbeddedRuntimeBinding::pushMessage(lua_State* L, std::string_view name, const haylen::core::Json& data) {
    lua::Stack::push(L, name);
    lua::JsonConverter::push(L, data);
}

void EmbeddedRuntimeBinding::pushRequests(lua_State* L, const EmbeddedRuntime::WindowRequests& requests) {
    lua_createtable(L, 0, 5);
    lua::Stack::push(L, requests.title);
    lua_setfield(L, -2, "title");
    lua::Stack::push(L, requests.fullscreen);
    lua_setfield(L, -2, "fullscreen");
    lua::Stack::push(L, requests.cursor);
    lua_setfield(L, -2, "cursor");
    lua::Stack::push(L, requests.mouseMode);
    lua_setfield(L, -2, "mouseMode");
    lua::Stack::push(L, requests.orientation);
    lua_setfield(L, -2, "orientation");
}

int EmbeddedRuntimeBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newRuntime", &lua::Binding::native<&newRuntime>},
        {"hosted", &lua::Binding::native<&hosted>},
        {"send", &lua::Binding::native<&sendToHost>},
        {"on", &lua::Binding::native<&onHost>},
        {"loadRecording", &lua::Binding::native<&EmbeddedRecordingBinding::load>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void EmbeddedRuntimeBinding::install(lua_State* L) {
    EmbeddedRecordingBinding::install(L);
    lua::ClassBuilder<EmbeddedRuntime>(L).property("id", &lua::Binding::native<&id>).property("focused", &lua::Binding::native<&focused>).property("status", &lua::Binding::native<&status>).property("destroyed", &lua::Binding::native<&destroyed>).property("texture", &lua::Binding::native<&texture>).property("width", &lua::Binding::native<&width>).property("height", &lua::Binding::native<&height>).property("density", &lua::Binding::native<&density>).property("safeArea", &lua::Binding::native<&safeArea>).property("exitStatus", &lua::Binding::native<&exitStatus>).property("title", &lua::Binding::native<&title>).property("fullscreen", &lua::Binding::native<&fullscreen>).property("cursor", &lua::Binding::native<&cursor>).property("mouseMode", &lua::Binding::native<&mouseMode>).property("orientation", &lua::Binding::native<&orientation>).property("recording", &lua::Binding::native<&recording>).property("playing", &lua::Binding::native<&playing>).property("leaks", &lua::Binding::native<&leaks>).function("start", &lua::Binding::native<&start>).function("stop", &lua::Binding::native<&stop>).function("restart", &lua::Binding::native<&restart>).function("pause", &lua::Binding::native<&pause>).function("resume", &lua::Binding::native<&resume>).function("destroy", &lua::Binding::native<&destroy>).function("resize", &lua::Binding::native<&resize>).function("send", &lua::Binding::native<&send>).function("captureAsync", &lua::Binding::native<&capture>).function("startRecording", &lua::Binding::native<&startRecording>).function("stopRecording", &lua::Binding::native<&stopRecording>).function("playAsync", &lua::Binding::native<&playAsync>).function("stopPlaying", &lua::Binding::native<&stopPlaying>).function("runCommandAsync", &lua::Binding::native<&runCommandAsync>).function("on", &lua::Binding::native<&on>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<EmbeddedRuntime>>).install();
    lua::Binding::preload(L, "haylen.embedded", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::platform
