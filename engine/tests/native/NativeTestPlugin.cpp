#include "NativeTestPlugin.hpp"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <memory>

#include <haylen/contract/c/HaylenContractVersion.h>

// The entry of the plugin, which the generated project of an app lists and the players find in the library by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_native_test(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    return native_test_plugin::NativeTestPlugin::define(kernel, definition);
}

namespace native_test_plugin {

const std::array<std::pair<std::string_view, NativeTestPlugin::Handler>, 5> NativeTestPlugin::kHandlers{{
    {"native-test.echo", &NativeTestPlugin::echo},
    {"native-test.echoBytes", &NativeTestPlugin::echoBytes},
    {"native-test.burst", &NativeTestPlugin::burst},
    {"native-test.fail", &NativeTestPlugin::failOnPurpose},
    {"native-test.wait", &NativeTestPlugin::wait},
}};

const HaylenPlatformBridgeHandlerTable NativeTestPlugin::kHandlerTable{.call = &NativeTestPlugin::call, .cancel = &NativeTestPlugin::cancelCall};
const HaylenPlatformScreenOpenerTable NativeTestPlugin::kOpenerTable{.open = &NativeTestPlugin::openScreen, .cancel = &NativeTestPlugin::cancelScreen};

HaylenResult NativeTestPlugin::define(const HaylenKernel*, HaylenPluginDefinition* definition) {
    auto plugin = std::make_unique<NativeTestPlugin>();
    const std::array<std::pair<const char*, HaylenObject*>, 10> services{{
        {HAYLEN_CORE_LIFETIMES_SERVICE, &plugin->lifetimes},
        {HAYLEN_CORE_LOG_SERVICE, &plugin->logService},
        {HAYLEN_CORE_TYPES_SERVICE, &plugin->types},
        {HAYLEN_CORE_EVENTS_SERVICE, &plugin->events},
        {HAYLEN_PLATFORM_BRIDGE_HANDLERS_SERVICE, &plugin->handlers},
        {HAYLEN_PLATFORM_SCREEN_OPENERS_SERVICE, &plugin->openers},
        {HAYLEN_PLATFORM_NATIVE_REPLIES_SERVICE, &plugin->replies},
        {HAYLEN_PLATFORM_STREAMS_SERVICE, &plugin->streams},
        {HAYLEN_PLATFORM_COVERS_SERVICE, &plugin->covers},
        {HAYLEN_PLATFORM_NATIVE_HANDLES_SERVICE, &plugin->nativeHandles},
    }};
    for (std::size_t index = 0; index < services.size(); ++index) {
        plugin->requirements[index] = {.service = text(services[index].first), .flags = 0, .resolved = services[index].second};
    }

    // A platform without a window of the system has no handles to hand out.
    plugin->requirements.back().flags = HAYLEN_REQUIREMENT_OPTIONAL;

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = text(kId);
    definition->name = text("Native Test");
    definition->version = text("1.0.0");
    definition->requirements = plugin->requirements.data();
    definition->requirementCount = plugin->requirements.size();
    definition->start = &NativeTestPlugin::start;
    definition->stop = &NativeTestPlugin::stop;
    definition->release = &NativeTestPlugin::release;
    definition->self = plugin.release();
    return HAYLEN_RESULT_OK;
}

void NativeTestPlugin::pushFrameLater(std::int32_t width, std::int32_t height, std::int32_t seed) {
    // clang-format off
    workers.run([this, width, height, seed] { pushFrame(width, height, seed); });
    // clang-format on
}

void NativeTestPlugin::pushToneLater(std::int32_t count, std::int32_t value) {
    // clang-format off
    workers.run([this, count, value] { pushTone(count, value); });
    // clang-format on
}

bool NativeTestPlugin::isReopenRefused() const {
    const auto* table = static_cast<const HaylenPlatformStreamsTable*>(streams.table);
    HaylenPlatformStreamsVideoOptions video{};
    video.header.type = HAYLEN_PLATFORM_STREAMS_VIDEO_OPTIONS_TYPE;
    video.plugin = text(kId);
    video.name = text("pattern");
    video.format = HAYLEN_PLATFORM_STREAMS_PIXEL_FORMAT_RGBA8;
    HaylenPlatformStreamsAudioOptions audio{};
    audio.header.type = HAYLEN_PLATFORM_STREAMS_AUDIO_OPTIONS_TYPE;
    audio.plugin = text(kId);
    audio.name = text("tone");
    audio.sampleRate = 8000;
    audio.channels = 2;
    audio.format = HAYLEN_PLATFORM_STREAMS_SAMPLE_FORMAT_INT16;
    audio.capacity = 4000;

    HaylenObject opened{};
    const bool videoRefused = table->openVideo(streams.self, &video, &opened, nullptr) == HAYLEN_RESULT_INVALID;
    const bool audioRefused = table->openAudio(streams.self, &audio, &opened, nullptr) == HAYLEN_RESULT_INVALID;
    return videoRefused && audioRefused;
}

void NativeTestPlugin::closeScreenLater() {
    // clang-format off
    workers.run([this, id = screen] { finishScreen(id, true, {{"closed", true}, {"thread", NativeTestWorkers::hasThreads()}}); });
    // clang-format on
}

std::uint64_t NativeTestPlugin::getWindow() const {
    if (nativeHandles.table == nullptr) {
        return 0;
    }

    HaylenPlatformNativeHandlesHandles handles{};
    static_cast<const HaylenPlatformNativeHandlesTable*>(nativeHandles.table)->get(nativeHandles.self, &handles);
    return handles.window;
}

void NativeTestPlugin::setCovered(bool covered) {
    if (covered) {
        HaylenObject cover{};
        if (static_cast<const HaylenPlatformCoversTable*>(covers.table)->cover(covers.self, &cover, nullptr) == HAYLEN_RESULT_OK) {
            held.push_back(cover);
        }

        return;
    }

    if (held.empty()) {
        return;
    }

    const HaylenObject cover = held.back();
    held.pop_back();
    static_cast<const HaylenPlatformCoverTable*>(cover.table)->release(cover.self);
}

std::int32_t NativeTestPlugin::getErrorCount() const {
    const std::scoped_lock lock(mutex);
    return errorCount;
}

std::string NativeTestPlugin::getLastError() const {
    const std::scoped_lock lock(mutex);
    return lastError;
}

HaylenString NativeTestPlugin::text(std::string_view value) noexcept {
    return {value.data(), value.size()};
}

std::string_view NativeTestPlugin::view(HaylenString value) noexcept {
    return {value.data, value.size};
}

// The JSON of a value, with bytes that are not UTF-8 replaced, since the text crosses into the engine.
std::string NativeTestPlugin::write(const Json& value) {
    return value.dump(-1, ' ', false, Json::error_handler_t::replace);
}

HaylenResult NativeTestPlugin::fail(HaylenError* error, std::string_view message) noexcept {
    if (error != nullptr && error->write != nullptr) {
        error->write(error->user, text(message), text({}));
    }

    return HAYLEN_RESULT_FAILED;
}

// Adds the handlers and the screen of the part under an owner that ends when the engine stops it, listens to the errors that stop the app and announces the part from a thread of its own with a retained event, which waits for a listener that connects later.
HaylenResult NativeTestPlugin::start(void* self, const HaylenKernel*, HaylenError* error) {
    auto& plugin = *static_cast<NativeTestPlugin*>(self);
    HaylenCoreLifetimesOptions options{};
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    const auto* lifetimes = static_cast<const HaylenCoreLifetimesTable*>(plugin.lifetimes.table);
    const HaylenResult created = lifetimes->create(plugin.lifetimes.self, &options, &plugin.owner, error);
    if (created != HAYLEN_RESULT_OK) {
        return created;
    }

    const HaylenResult added = plugin.addHandlers(error);
    if (added != HAYLEN_RESULT_OK) {
        return added;
    }

    const HaylenResult listened = plugin.listenToErrors(error);
    if (listened != HAYLEN_RESULT_OK) {
        return listened;
    }

    plugin.log("The native test part is ready.");
    // clang-format off
    plugin.workers.run([&plugin] { plugin.announce(); });
    // clang-format on
    return HAYLEN_RESULT_OK;
}

void NativeTestPlugin::stop(void* self) {
    auto& plugin = *static_cast<NativeTestPlugin*>(self);
    plugin.workers.end();
    while (!plugin.held.empty()) {
        plugin.setCovered(false);
    }

    static_cast<const HaylenCoreLifetimesTable*>(plugin.lifetimes.table)->end(plugin.lifetimes.self, std::exchange(plugin.owner, 0));
}

// The engine stops only a part that started, so the owner that a failed start left ends here.
void NativeTestPlugin::release(void* self) {
    const std::unique_ptr<NativeTestPlugin> plugin(static_cast<NativeTestPlugin*>(self));
    if (plugin->owner != 0) {
        stop(self);
    }
}

HaylenResult NativeTestPlugin::addHandlers(HaylenError* error) {
    const auto* table = static_cast<const HaylenPlatformBridgeHandlersTable*>(handlers.table);
    const HaylenObject handler{&kHandlerTable, this};
    for (const auto& entry : kHandlers) {
        HaylenHandle handle = 0;
        const HaylenResult added = table->add(handlers.self, text(entry.first), handler, owner, &handle, error);
        if (added != HAYLEN_RESULT_OK) {
            return added;
        }
    }

    HaylenHandle handle = 0;
    const HaylenObject opener{&kOpenerTable, this};
    return static_cast<const HaylenPlatformScreenOpenersTable*>(openers.table)->add(openers.self, text(kId), text("panel"), opener, owner, &handle, error);
}

// The part reads the message of each error through the type registry, as it reads every event of the engine.
HaylenResult NativeTestPlugin::listenToErrors(HaylenError* error) {
    const auto* registry = static_cast<const HaylenCoreTypesTable*>(types.table);
    std::uint32_t type = 0;
    const HaylenResult found = registry->find(types.self, text("AppErrorRaised"), &type, error);
    if (found != HAYLEN_RESULT_OK) {
        return found;
    }

    const HaylenResult property = registry->findProperty(types.self, type, text("message"), &messageProperty, error);
    if (property != HAYLEN_RESULT_OK) {
        return property;
    }

    HaylenCoreEventsListenOptions options{};
    options.header.type = HAYLEN_CORE_EVENTS_LISTEN_OPTIONS_TYPE;
    options.owner = owner;
    const HaylenCallback listener{.invoke = &NativeTestPlugin::hearError, .user = this, .release = nullptr};
    return static_cast<const HaylenCoreEventsTable*>(events.table)->listen(events.self, type, listener, &options, error);
}

// The engine hands JSON text, which the part reads without exceptions, since none may cross the contract.
HaylenResult NativeTestPlugin::call(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error) {
    auto& plugin = *static_cast<NativeTestPlugin*>(self);
    try {
        const Json params = Json::parse(view(call->params), nullptr, false);
        const auto handler = std::ranges::find(kHandlers, view(call->method), &std::pair<std::string_view, Handler>::first);
        (plugin.*(handler->second))(call->id, params, std::span(call->buffers, call->buffersCount));
        return HAYLEN_RESULT_OK;
    } catch (const std::exception& failure) {
        return fail(error, failure.what());
    }
}

// The call of `wait` never answers by itself, so its cancel reports that the app ended it.
void NativeTestPlugin::cancelCall(void* self, std::uint64_t id) {
    static_cast<const NativeTestPlugin*>(self)->emit("native-test.cancelled", {{"call", id}});
}

// Opens the screen `panel`, which sends `screenOpened` with its parameters and their bytes, and stays open until the test ends it or the app gives it up.
HaylenResult NativeTestPlugin::openScreen(void* self, const HaylenPlatformScreensRequest* request, HaylenError* error) {
    auto& plugin = *static_cast<NativeTestPlugin*>(self);
    try {
        plugin.screen = request->id;
        const Json payload{{"params", Json::parse(view(request->params), nullptr, false)}, {"buffers", request->buffersCount}};
        plugin.emit("native-test.screenOpened", payload, std::span(request->buffers, request->buffersCount));
        return HAYLEN_RESULT_OK;
    } catch (const std::exception& failure) {
        return fail(error, failure.what());
    }
}

// Closes the panel that the app gave up, which ends it as `cancelled`.
void NativeTestPlugin::cancelScreen(void* self, std::uint64_t id) {
    static_cast<const NativeTestPlugin*>(self)->finishScreen(id, false, {{"message", "The panel closed."}, {"code", "cancelled"}});
}

// Keeps the message of the last error that stopped an app and counts the errors, which the tests read back.
HaylenResult NativeTestPlugin::hearError(void* user, const HaylenStruct* arguments, HaylenError* error) {
    auto& plugin = *static_cast<NativeTestPlugin*>(user);
    const auto* delivery = reinterpret_cast<const HaylenCoreEventsDelivery*>(arguments);
    HaylenVariant message{};
    const auto* registry = static_cast<const HaylenCoreTypesTable*>(plugin.types.table);
    const HaylenResult read = registry->read(plugin.types.self, delivery->event, plugin.messageProperty, &message, error);
    if (read != HAYLEN_RESULT_OK) {
        return read;
    }

    const std::scoped_lock lock(plugin.mutex);
    plugin.lastError = view(message.value.string);
    ++plugin.errorCount;
    return HAYLEN_RESULT_OK;
}

// Answers from a thread of the part with the parameters it received.
void NativeTestPlugin::echo(std::uint64_t call, const Json& params, std::span<const HaylenBytes>) {
    // clang-format off
    workers.run([this, call, params] { answerEcho(call, params); });
    // clang-format on
}

// Copies the first buffer of the call for a thread of the part, which answers with those bytes and the same bytes reversed.
void NativeTestPlugin::echoBytes(std::uint64_t call, const Json&, std::span<const HaylenBytes> buffers) {
    std::vector<std::uint8_t> bytes;
    if (!buffers.empty()) {
        const auto* first = static_cast<const std::uint8_t*>(buffers.front().data);
        bytes.assign(first, first + buffers.front().size);
    }

    // clang-format off
    workers.run([this, call, copied = std::move(bytes)] { answerBytes(call, copied); });
    // clang-format on
}

// Sends `count` batched events at once, each with one byte that counts them, which reach the app in one list.
void NativeTestPlugin::burst(std::uint64_t call, const Json& params, std::span<const HaylenBytes>) {
    const auto found = params.find("count");
    const bool hasCount = params.is_object() && found != params.end() && found->is_number_integer();
    const std::int32_t count = hasCount ? found->get<std::int32_t>() : 0;

    for (std::int32_t index = 0; index < count; ++index) {
        const auto value = static_cast<std::uint8_t>(index);
        const std::array<HaylenBytes, 1> buffer{{{.data = &value, .size = 1}}};
        emit("native-test.burst", {{"index", index}, {"byte", {{"$bytes", 0}}}}, buffer, true);
    }

    resolve(call, true, nullptr);
}

void NativeTestPlugin::failOnPurpose(std::uint64_t call, const Json&, std::span<const HaylenBytes>) {
    resolve(call, false, {{"message", "The native test failed on purpose."}, {"code", "nativeTestFailure"}, {"data", {{"reason", "requested"}}}});
}

// Leaves the call pending until the app gives it up.
void NativeTestPlugin::wait(std::uint64_t, const Json&, std::span<const HaylenBytes>) {}

void NativeTestPlugin::resolve(std::uint64_t call, bool ok, const Json& value, std::span<const HaylenBytes> buffers) const {
    const std::string answer = write(value);
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = text(answer);
    reply.buffers = buffers.data();
    reply.buffersCount = buffers.size();
    static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->resolve(replies.self, &reply, nullptr);
}

void NativeTestPlugin::emit(std::string_view event, const Json& payload, std::span<const HaylenBytes> buffers, bool batched, bool retain) const {
    const std::string written = write(payload);
    HaylenPlatformNativeRepliesEvent sent{};
    sent.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_EVENT_TYPE;
    sent.name = text(event);
    sent.payload = text(written);
    sent.buffers = buffers.data();
    sent.buffersCount = buffers.size();
    sent.retain = retain;
    sent.batched = batched;
    sent.keep = retain;
    static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->emit(replies.self, &sent, nullptr);
}

void NativeTestPlugin::finishScreen(std::uint64_t id, bool ok, const Json& value) const {
    const std::string result = write(value);
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = id;
    reply.ok = ok;
    reply.value = text(result);
    static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->finishScreen(replies.self, &reply, nullptr);
}

void NativeTestPlugin::log(std::string_view message) const {
    HaylenCoreLogRecord record{};
    record.header.type = HAYLEN_CORE_LOG_RECORD_TYPE;
    record.level = HAYLEN_CORE_LOG_LEVEL_INFO;
    record.message = text(message);
    static_cast<const HaylenCoreLogTable*>(logService.table)->write(logService.self, &record, nullptr);
}

void NativeTestPlugin::announce() const {
    emit("native-test.ready", {{"plugin", kId}, {"thread", NativeTestWorkers::hasThreads()}}, {}, false, true);
}

// Sends the event `echoed` before the answer, both from the same thread of the part.
void NativeTestPlugin::answerEcho(std::uint64_t call, const Json& params) const {
    emit("native-test.echoed", {{"echo", params}, {"thread", NativeTestWorkers::hasThreads()}});
    resolve(call, true, {{"echo", params}, {"thread", NativeTestWorkers::hasThreads()}});
}

// Refers to the bytes it received and to the reversed bytes in the opposite order of the buffers.
void NativeTestPlugin::answerBytes(std::uint64_t call, const std::vector<std::uint8_t>& bytes) const {
    const std::vector<std::uint8_t> reversed(bytes.rbegin(), bytes.rend());
    const std::array<HaylenBytes, 2> buffers{{{.data = reversed.data(), .size = reversed.size()}, {.data = bytes.data(), .size = bytes.size()}}};
    resolve(call, true, {{"same", {{"$bytes", 1}}}, {"reversed", {{"$bytes", 0}}}, {"size", bytes.size()}}, buffers);
}

void NativeTestPlugin::pushFrame(std::int32_t width, std::int32_t height, std::int32_t seed) const {
    const auto* table = static_cast<const HaylenPlatformStreamsTable*>(streams.table);
    HaylenPlatformStreamsVideoOptions options{};
    options.header.type = HAYLEN_PLATFORM_STREAMS_VIDEO_OPTIONS_TYPE;
    options.plugin = text(kId);
    options.name = text("pattern");
    options.format = HAYLEN_PLATFORM_STREAMS_PIXEL_FORMAT_BGRA8;
    HaylenObject stream{};
    if (table->openVideo(streams.self, &options, &stream, nullptr) != HAYLEN_RESULT_OK) {
        return;
    }

    const auto columns = static_cast<std::size_t>(width);
    const auto rows = static_cast<std::size_t>(height);
    const std::size_t stride = columns * 4 + 4;
    std::vector<std::uint8_t> pixels(stride * rows);
    for (std::size_t row = 0; row < rows; ++row) {
        for (std::size_t column = 0; column < columns; ++column) {
            const std::size_t pixel = row * stride + column * 4;
            pixels[pixel] = static_cast<std::uint8_t>(seed);
            pixels[pixel + 1] = static_cast<std::uint8_t>(seed + 1);
            pixels[pixel + 2] = static_cast<std::uint8_t>(seed + 2);
            pixels[pixel + 3] = 255;
        }
    }

    HaylenPlatformVideoStreamFrame frame{};
    frame.header.type = HAYLEN_PLATFORM_VIDEO_STREAM_FRAME_TYPE;
    frame.pixels = {.data = pixels.data(), .size = pixels.size()};
    frame.width = static_cast<std::uint32_t>(width);
    frame.height = static_cast<std::uint32_t>(height);
    frame.stride = static_cast<std::uint32_t>(stride);
    frame.timestamp = seed / 10.0;
    static_cast<const HaylenPlatformVideoStreamTable*>(stream.table)->push(stream.self, &frame, nullptr);
}

void NativeTestPlugin::pushTone(std::int32_t count, std::int32_t value) const {
    const auto* table = static_cast<const HaylenPlatformStreamsTable*>(streams.table);
    HaylenPlatformStreamsAudioOptions options{};
    options.header.type = HAYLEN_PLATFORM_STREAMS_AUDIO_OPTIONS_TYPE;
    options.plugin = text(kId);
    options.name = text("tone");
    options.sampleRate = 8000;
    options.channels = 1;
    options.format = HAYLEN_PLATFORM_STREAMS_SAMPLE_FORMAT_INT16;
    options.capacity = 4000;
    HaylenObject stream{};
    if (table->openAudio(streams.self, &options, &stream, nullptr) != HAYLEN_RESULT_OK) {
        return;
    }

    const std::vector<std::int16_t> samples(static_cast<std::size_t>(count), static_cast<std::int16_t>(value));
    std::uint64_t frames = 0;
    static_cast<const HaylenPlatformAudioStreamTable*>(stream.table)->push(stream.self, {.data = samples.data(), .size = samples.size() * sizeof(std::int16_t)}, &frames, nullptr);
}

} // namespace native_test_plugin
