#include "NativeDemoServices.hpp"

#include <algorithm>
#include <utility>

#include "Contract.hpp"

namespace native_demo_plugin {

void NativeDemoServices::require(std::span<HaylenServiceRequirement, kRequirementCount> requirements) {
    const std::array<std::pair<const char*, HaylenObject*>, kRequirementCount> services{{
        {HAYLEN_CORE_TYPES_SERVICE, &types},
        {HAYLEN_CORE_EVENTS_SERVICE, &events},
        {HAYLEN_CORE_LIFETIMES_SERVICE, &lifetimes},
        {HAYLEN_PLATFORM_BRIDGE_HANDLERS_SERVICE, &handlers},
        {HAYLEN_PLATFORM_SCREEN_OPENERS_SERVICE, &openers},
        {HAYLEN_PLATFORM_NATIVE_REPLIES_SERVICE, &replies},
        {HAYLEN_PLATFORM_STREAMS_SERVICE, &streams},
        {HAYLEN_PLATFORM_DATA_VIEWS_SERVICE, &views},
        {HAYLEN_PLATFORM_NATIVE_HANDLES_SERVICE, &handles},
        {HAYLEN_PLATFORM_NATIVE_CALLS_SERVICE, &calls},
        {HAYLEN_PLATFORM_NATIVE_VIEW_MAKERS_SERVICE, &viewMakers},
        {HAYLEN_GPU_NATIVE_INTEROP_SERVICE, &gpu},
        {HAYLEN_CORE_LOG_SERVICE, &log},
    }};
    for (std::size_t index = 0; index < services.size(); ++index) {
        requirements[index] = {.service = text(services[index].first), .flags = 0, .resolved = services[index].second};
    }

    // Only a platform that hands out the handles of its window has them, only a platform with native parts in a language of its own answers calls in them, only Windows and Linux show the native views of engine parts, and only an app with a GPU has a graphics device.
    requirements[8].flags = HAYLEN_REQUIREMENT_OPTIONAL;
    requirements[9].flags = HAYLEN_REQUIREMENT_OPTIONAL;
    requirements[10].flags = HAYLEN_REQUIREMENT_OPTIONAL;
    requirements[11].flags = HAYLEN_REQUIREMENT_OPTIONAL;
}

HaylenResult NativeDemoServices::findPlatformPart(bool& found, HaylenError* error) const {
    found = false;
    if (calls.table == nullptr) {
        return HAYLEN_RESULT_OK;
    }

    HaylenPlatformNativeCallsPlugins plugins{};
    plugins.header.type = HAYLEN_PLATFORM_NATIVE_CALLS_PLUGINS_TYPE;
    const HaylenResult listed = static_cast<const HaylenPlatformNativeCallsTable*>(calls.table)->getPlugins(calls.self, &plugins, error);
    if (listed != HAYLEN_RESULT_OK) {
        return listed;
    }

    const std::span ids(plugins.ids, plugins.idsCount);
    found = std::ranges::any_of(ids, [](HaylenString id) { return Contract::view(id) == "native-demo"; });
    return HAYLEN_RESULT_OK;
}

HaylenResult NativeDemoServices::start(HaylenError* error) {
    HaylenCoreLifetimesOptions options{};
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    return static_cast<const HaylenCoreLifetimesTable*>(lifetimes.table)->create(lifetimes.self, &options, &owner, error);
}

void NativeDemoServices::stop() {
    if (owner == 0) {
        return;
    }

    static_cast<const HaylenCoreLifetimesTable*>(lifetimes.table)->end(lifetimes.self, std::exchange(owner, 0));
}

HaylenResult NativeDemoServices::add(std::span<const std::string_view> methods, std::span<const std::string_view> screens, Parts parts, HaylenError* error) const {
    HaylenHandle handle = 0;
    const auto* handlerTable = static_cast<const HaylenPlatformBridgeHandlersTable*>(handlers.table);
    for (const std::string_view method : methods) {
        const HaylenResult added = handlerTable->add(handlers.self, text(method), parts.handler, owner, &handle, error);
        if (added != HAYLEN_RESULT_OK) {
            return added;
        }
    }

    const auto* openerTable = static_cast<const HaylenPlatformScreenOpenersTable*>(openers.table);
    for (const std::string_view screen : screens) {
        const HaylenResult added = openerTable->add(openers.self, text("native-demo"), text(screen), parts.opener, owner, &handle, error);
        if (added != HAYLEN_RESULT_OK) {
            return added;
        }
    }

    return HAYLEN_RESULT_OK;
}

HaylenResult NativeDemoServices::addViewMaker(std::string_view view, HaylenObject maker, HaylenError* error) const {
    if (viewMakers.table == nullptr) {
        return HAYLEN_RESULT_OK;
    }

    HaylenHandle handle = 0;
    return static_cast<const HaylenPlatformNativeViewMakersTable*>(viewMakers.table)->add(viewMakers.self, text("native-demo"), text(view), maker, owner, &handle, error);
}

// The part reads the message, the file and the line of each error through the type registry, as it reads every event of the engine.
HaylenResult NativeDemoServices::listenToErrors(HaylenCallback listener, HaylenError* error) {
    const auto* registry = static_cast<const HaylenCoreTypesTable*>(types.table);
    std::uint32_t type = 0;
    const HaylenResult found = registry->find(types.self, text("AppErrorRaised"), &type, error);
    if (found != HAYLEN_RESULT_OK) {
        return found;
    }

    constexpr std::array<std::string_view, 3> names{"message", "file", "line"};
    for (std::size_t index = 0; index < names.size(); ++index) {
        const HaylenResult property = registry->findProperty(types.self, type, text(names[index]), &errorProperties[index], error);
        if (property != HAYLEN_RESULT_OK) {
            return property;
        }
    }

    HaylenCoreEventsListenOptions options{};
    options.header.type = HAYLEN_CORE_EVENTS_LISTEN_OPTIONS_TYPE;
    options.owner = owner;
    return static_cast<const HaylenCoreEventsTable*>(events.table)->listen(events.self, type, listener, &options, error);
}

NativeDemoServices::AppError NativeDemoServices::readError(const HaylenStruct* arguments) const {
    const auto* delivery = reinterpret_cast<const HaylenCoreEventsDelivery*>(arguments);
    const HaylenVariant line = readProperty(delivery->event, errorProperties[2]);
    return {.message = readText(delivery->event, errorProperties[0]), .file = readText(delivery->event, errorProperties[1]), .line = line.kind == HAYLEN_VARIANT_INTEGER ? line.value.integer : 0};
}

void NativeDemoServices::resolve(std::uint64_t call, bool ok, std::string_view json, std::span<const HaylenBytes> buffers) const {
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = text(json);
    reply.buffers = buffers.data();
    reply.buffersCount = buffers.size();
    std::string message;
    HaylenError error = Contract::into(message);
    logFailure(static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->resolve(replies.self, &reply, &error), message);
}

void NativeDemoServices::emit(std::string_view event, std::string_view json, bool retain, bool batched) const {
    HaylenPlatformNativeRepliesEvent sent{};
    sent.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_EVENT_TYPE;
    sent.name = text(event);
    sent.payload = text(json);
    sent.retain = retain;
    sent.batched = batched;
    sent.keep = retain;
    std::string message;
    HaylenError error = Contract::into(message);
    logFailure(static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->emit(replies.self, &sent, &error), message);
}

void NativeDemoServices::finishScreen(std::uint64_t screen, bool ok, std::string_view json) const {
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = screen;
    reply.ok = ok;
    reply.value = text(json);
    std::string message;
    HaylenError error = Contract::into(message);
    logFailure(static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->finishScreen(replies.self, &reply, &error), message);
}

void NativeDemoServices::logError(std::string_view message) const noexcept {
    HaylenCoreLogRecord record{};
    record.header.type = HAYLEN_CORE_LOG_RECORD_TYPE;
    record.level = HAYLEN_CORE_LOG_LEVEL_ERROR;
    record.message = text(message);
    static_cast<const HaylenCoreLogTable*>(log.table)->write(log.self, &record, nullptr);
}

HaylenPlatformNativeHandlesHandles NativeDemoServices::getWindow() const {
    HaylenPlatformNativeHandlesHandles window{};
    window.header.type = HAYLEN_PLATFORM_NATIVE_HANDLES_HANDLES_TYPE;
    if (handles.table != nullptr) {
        static_cast<const HaylenPlatformNativeHandlesTable*>(handles.table)->get(handles.self, &window);
    }

    return window;
}

std::uint64_t NativeDemoServices::getGpuAdapter() const {
    if (gpu.table == nullptr) {
        return 0;
    }

    HaylenGpuNativeHandles device{};
    device.header.type = HAYLEN_GPU_NATIVE_HANDLES_TYPE;
    static_cast<const HaylenGpuNativeInteropTable*>(gpu.table)->getHandles(gpu.self, &device);
    return device.adapter;
}

HaylenObject NativeDemoServices::openVideo(std::string_view name, std::uint32_t format, std::uint32_t width, std::uint32_t height) const {
    HaylenPlatformStreamsVideoOptions options{};
    options.header.type = HAYLEN_PLATFORM_STREAMS_VIDEO_OPTIONS_TYPE;
    options.plugin = text("native-demo");
    options.name = text(name);
    options.format = format;
    options.width = width;
    options.height = height;
    HaylenObject stream{};
    std::string message;
    HaylenError error = Contract::into(message);
    Contract::require(static_cast<const HaylenPlatformStreamsTable*>(streams.table)->openVideo(streams.self, &options, &stream, &error), message);
    return stream;
}

HaylenObject NativeDemoServices::openAudio(std::string_view name, std::uint32_t sampleRate, std::uint32_t channels, std::uint32_t format, std::uint32_t capacity) const {
    HaylenPlatformStreamsAudioOptions options{};
    options.header.type = HAYLEN_PLATFORM_STREAMS_AUDIO_OPTIONS_TYPE;
    options.plugin = text("native-demo");
    options.name = text(name);
    options.sampleRate = sampleRate;
    options.channels = channels;
    options.format = format;
    options.capacity = capacity;
    HaylenObject stream{};
    std::string message;
    HaylenError error = Contract::into(message);
    Contract::require(static_cast<const HaylenPlatformStreamsTable*>(streams.table)->openAudio(streams.self, &options, &stream, &error), message);
    return stream;
}

void NativeDemoServices::pushVideo(HaylenObject stream, std::span<const std::uint8_t> pixels, std::uint32_t width, std::uint32_t height, std::uint32_t stride, double timestamp) {
    HaylenPlatformVideoStreamFrame frame{};
    frame.header.type = HAYLEN_PLATFORM_VIDEO_STREAM_FRAME_TYPE;
    frame.pixels = {.data = pixels.data(), .size = pixels.size()};
    frame.width = width;
    frame.height = height;
    frame.stride = stride;
    frame.timestamp = timestamp;
    std::string message;
    HaylenError error = Contract::into(message);
    Contract::require(static_cast<const HaylenPlatformVideoStreamTable*>(stream.table)->push(stream.self, &frame, &error), message);
}

bool NativeDemoServices::importsGpuFrames(HaylenObject stream, std::uint32_t kind) {
    return static_cast<const HaylenPlatformVideoStreamTable*>(stream.table)->importsGpuFrames(stream.self, kind, HAYLEN_GPU_FRAME_FORMAT_BGRA8);
}

void NativeDemoServices::pushAudio(HaylenObject stream, std::span<const std::int16_t> samples) {
    std::uint64_t frames = 0;
    const HaylenBytes bytes{.data = samples.data(), .size = samples.size_bytes()};
    std::string message;
    HaylenError error = Contract::into(message);
    Contract::require(static_cast<const HaylenPlatformAudioStreamTable*>(stream.table)->push(stream.self, bytes, &frames, &error), message);
}

varn_dataview* NativeDemoServices::allocateView(std::uint64_t size) const {
    varn_dataview* view = nullptr;
    if (static_cast<const HaylenPlatformDataViewsTable*>(views.table)->allocate(views.self, size, &view, nullptr) != HAYLEN_RESULT_OK) {
        return nullptr;
    }

    return view;
}

void NativeDemoServices::releaseView(varn_dataview* view) const {
    std::string message;
    HaylenError error = Contract::into(message);
    logFailure(static_cast<const HaylenPlatformDataViewsTable*>(views.table)->release(views.self, view, &error), message);
}

std::span<const std::uint8_t> NativeDemoServices::readView(varn_dataview* view) const {
    HaylenBytes bytes{};
    std::string message;
    HaylenError error = Contract::into(message);
    Contract::require(static_cast<const HaylenPlatformDataViewsTable*>(views.table)->read(views.self, view, &bytes, &error), message);
    return {static_cast<const std::uint8_t*>(bytes.data), bytes.size};
}

void NativeDemoServices::writeView(varn_dataview* view, std::uint64_t offset, std::span<const std::byte> bytes) const {
    std::string message;
    HaylenError error = Contract::into(message);
    Contract::require(static_cast<const HaylenPlatformDataViewsTable*>(views.table)->write(views.self, view, offset, {.data = bytes.data(), .size = bytes.size()}, &error), message);
}

std::string NativeDemoServices::getToken(varn_dataview* view) const {
    HaylenString token{};
    std::string message;
    HaylenError error = Contract::into(message);
    Contract::require(static_cast<const HaylenPlatformDataViewsTable*>(views.table)->getToken(views.self, view, &token, &error), message);
    return {token.data, token.size};
}

HaylenString NativeDemoServices::text(std::string_view value) noexcept {
    return {value.data(), value.size()};
}

HaylenVariant NativeDemoServices::readProperty(HaylenInstance event, std::uint32_t property) const {
    HaylenVariant value{};
    std::string message;
    HaylenError error = Contract::into(message);
    Contract::require(static_cast<const HaylenCoreTypesTable*>(types.table)->read(types.self, event, property, &value, &error), message);
    return value;
}

std::string NativeDemoServices::readText(HaylenInstance event, std::uint32_t property) const {
    const HaylenVariant value = readProperty(event, property);
    if (value.kind != HAYLEN_VARIANT_STRING) {
        return {};
    }

    return {value.value.string.data, value.value.string.size};
}

void NativeDemoServices::logFailure(HaylenResult result, std::string_view message) const noexcept {
    if (result != HAYLEN_RESULT_OK) {
        logError(message);
    }
}

} // namespace native_demo_plugin
