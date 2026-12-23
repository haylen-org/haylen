#include "NativeDemoDesktop.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <exception>
#include <numbers>
#include <stdexcept>
#include <string>
#include <thread>

#include "NativeDemoPicture.hpp"
#include "NativeDemoPng.hpp"
#include "NativeDemoScreen.hpp"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <shellapi.h>
#else
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#if defined(__APPLE__)
#include <crt_externs.h>
#endif

namespace native_demo {

const std::array<std::pair<std::string_view, NativeDemoDesktop::Handler>, 20> NativeDemoDesktop::kHandlers{{
    {"echo", &NativeDemoDesktop::echo}, {"echoBytes", &NativeDemoDesktop::echoBytes}, {"generatedImage", &NativeDemoDesktop::generatedImage}, {"captureFrame", &NativeDemoDesktop::captureFrame}, {"checksumView", &NativeDemoDesktop::checksumView}, {"startVideo", &NativeDemoDesktop::startVideo}, {"stopVideo", &NativeDemoDesktop::stopVideo}, {"startTone", &NativeDemoDesktop::startTone}, {"stopTone", &NativeDemoDesktop::stopTone}, {"burst", &NativeDemoDesktop::burst}, {"compute", &NativeDemoDesktop::compute}, {"fail", &NativeDemoDesktop::failOnPurpose}, {"wait", &NativeDemoDesktop::wait}, {"ticks", &NativeDemoDesktop::ticks}, {"start", &NativeDemoDesktop::startApp}, {"products", &NativeDemoDesktop::products}, {"restorePurchases", &NativeDemoDesktop::restorePurchases}, {"currentUser", &NativeDemoDesktop::currentUser}, {"signOut", &NativeDemoDesktop::signOut}, {"openApp", &NativeDemoDesktop::openApp},
}};

const std::array<std::pair<std::string_view, std::string_view>, 17> NativeDemoDesktop::kUnsupported{{
    {"parameters", "The desktop half of the engine part leaves the parameters of the plugin to its Lua API."},
    {"showScreen", "The desktops show the views of engine parts only inside the GUIs, so the plugin cannot show a native screen over the app."},
    {"pickFile", "The desktop systems share no API for a file picker, so the desktop half of the plugin has none."},
    {"startCamera", "The desktop systems capture the camera through APIs of their own, AVFoundation, Media Foundation and V4L2, which the desktop half of the plugin leaves to the native parts of real plugins."},
    {"stopCamera", "The desktop systems capture the camera through APIs of their own, AVFoundation, Media Foundation and V4L2, which the desktop half of the plugin leaves to the native parts of real plugins."},
    {"takePhoto", "The desktop systems capture the camera through APIs of their own, AVFoundation, Media Foundation and V4L2, which the desktop half of the plugin leaves to the native parts of real plugins."},
    {"startMicrophone", "The desktop systems record the microphone through APIs of their own, which the desktop half of the plugin leaves to the native parts of real plugins."},
    {"stopMicrophone", "The desktop systems record the microphone through APIs of their own, which the desktop half of the plugin leaves to the native parts of real plugins."},
    {"location", "The desktop systems tell the location through services of their own, which the desktop half of the plugin leaves to the native parts of real plugins."},
    {"share", "The desktop systems share no API for a share sheet, so the desktop half of the plugin has none."},
    {"showMap", "The desktops show the views of engine parts only inside the GUIs, so the plugin cannot place a map over the app."},
    {"removeMap", "The desktops show the views of engine parts only inside the GUIs, so the plugin cannot place a map over the app."},
    {"showBanner", "The desktops show the views of engine parts only inside the GUIs, so the plugin cannot place a banner over the app."},
    {"setBannerVisible", "The desktops show the views of engine parts only inside the GUIs, so the plugin cannot place a banner over the app."},
    {"removeBanner", "The desktops show the views of engine parts only inside the GUIs, so the plugin cannot place a banner over the app."},
    {"showVirtualController", "Only iPhones and iPads with iOS 17 or later connect the virtual controller of GameController."},
    {"hideVirtualController", "Only iPhones and iPads with iOS 17 or later connect the virtual controller of GameController."},
}};

const std::array<std::pair<std::string_view, NativeDemoDesktop::Opener>, 5> NativeDemoDesktop::kScreens{{
    {"confirm", &NativeDemoDesktop::openConfirm},
    {"purchase", &NativeDemoDesktop::openPurchase},
    {"interstitial", &NativeDemoDesktop::openInterstitial},
    {"rewarded", &NativeDemoDesktop::openRewarded},
    {"signIn", &NativeDemoDesktop::openSignIn},
}};

const HaylenPlatformBridgeHandlerTable NativeDemoDesktop::kHandlerTable{&NativeDemoDesktop::handleCall, &NativeDemoDesktop::cancelCall};
const HaylenPlatformScreenOpenerTable NativeDemoDesktop::kOpenerTable{&NativeDemoDesktop::openScreen, &NativeDemoDesktop::cancelScreen};

NativeDemoDesktop::NativeDemoDesktop(NativeDemoServices& contract) : services(contract) {
    for (const auto& [name, handler] : kHandlers) {
        methods.push_back(std::string(kPrefix) + std::string(name));
    }
    for (const auto& [name, message] : kUnsupported) {
        methods.push_back(std::string(kPrefix) + std::string(name));
    }
}

HaylenResult NativeDemoDesktop::start(HaylenError* error) {
    if (services.hasPlatformPart()) {
        return HAYLEN_RESULT_OK;
    }

    const HaylenResult added = add(error);
    if (added != HAYLEN_RESULT_OK) {
        return added;
    }

    emit("native-demo.loaded", {{"language", kLanguage}, {"platform", kPlatform}}, true);
    return HAYLEN_RESULT_OK;
}

HaylenResult NativeDemoDesktop::add(HaylenError* error) {
    const std::vector<std::string_view> names(methods.begin(), methods.end());
    std::array<std::string_view, kScreens.size()> screens{};
    std::ranges::transform(kScreens, screens.begin(), &std::pair<std::string_view, Opener>::first);
    const NativeDemoServices::Parts parts{.handler = {&kHandlerTable, this}, .opener = {&kOpenerTable, this}};
    const HaylenResult added = services.add(names, screens, parts, error);
    if (added != HAYLEN_RESULT_OK) {
        return added;
    }

    const HaylenCallback listener{.invoke = &NativeDemoDesktop::hearError, .user = this, .release = nullptr};
    const HaylenResult listened = services.listenToErrors(listener, error);
    if (listened != HAYLEN_RESULT_OK) {
        return listened;
    }

    return views.add(error);
}

// The engine hands JSON text, which the part reads without letting an exception cross the contract.
HaylenResult NativeDemoDesktop::handleCall(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error) {
    auto& part = *static_cast<NativeDemoDesktop*>(self);
    try {
        const std::string_view name = view(call->method).substr(kPrefix.size());
        const Json params = Json::parse(view(call->params), nullptr, false);
        const Call request{.id = call->id, .params = params, .buffers = std::span(call->buffers, call->buffersCount), .views = std::span(call->views, call->viewsCount)};
        const auto handler = std::ranges::find(kHandlers, name, &std::pair<std::string_view, Handler>::first);
        if (handler != kHandlers.end()) {
            (part.*(handler->second))(request);
            return HAYLEN_RESULT_OK;
        }

        const auto unsupported = std::ranges::find(kUnsupported, name, &std::pair<std::string_view, std::string_view>::first);
        part.failUnsupported(call->id, unsupported->second);
        return HAYLEN_RESULT_OK;
    } catch (const std::exception& failure) {
        return fail(error, failure.what());
    }
}

// The call of `wait` never answers by itself, so its cancel reports that the app ended it, while the other calls answer before a cancel matters.
void NativeDemoDesktop::cancelCall(void* self, std::uint64_t id) {
    auto& part = *static_cast<NativeDemoDesktop*>(self);
    const auto found = std::ranges::find(part.waits, id, &Wait::call);
    if (found == part.waits.end()) {
        return;
    }

    part.emit("native-demo.waitCancelled", {{"token", found->token}, {"language", kLanguage}});
    part.waits.erase(found);
}

HaylenResult NativeDemoDesktop::openScreen(void* self, const HaylenPlatformScreensRequest* request, HaylenError* error) {
    auto& part = *static_cast<NativeDemoDesktop*>(self);
    try {
        const Json params = Json::parse(view(request->params), nullptr, false);
        const auto opener = std::ranges::find(kScreens, view(request->screen), &std::pair<std::string_view, Opener>::first);
        (part.*(opener->second))(request->id, params);
        return HAYLEN_RESULT_OK;
    } catch (const std::exception& failure) {
        return fail(error, failure.what());
    }
}

void NativeDemoDesktop::cancelScreen(void*, std::uint64_t id) {
    NativeDemoScreen::cancel(id);
}

// Keeps the message, the file and the line of the error that stopped the app, which the next app receives when it sends `start`.
HaylenResult NativeDemoDesktop::hearError(void* user, const HaylenStruct* arguments, HaylenError* error) {
    auto& part = *static_cast<NativeDemoDesktop*>(user);
    try {
        const NativeDemoServices::AppError heard = part.services.readError(arguments);
        part.lastError = write({{"message", heard.message}, {"file", heard.file}, {"line", heard.line}, {"language", kLanguage}});
        return HAYLEN_RESULT_OK;
    } catch (const std::exception& failure) {
        return fail(error, failure.what());
    }
}

// Opens the confirm screen, a native window over the window of the app, with the title and the question of the parameters.
void NativeDemoDesktop::openConfirm(std::uint64_t screen, const Json& params) {
    const std::string_view via = "a window over the window of the app";
    NativeDemoScreen::Content content{
        .title = readText(params, "title", "Native Demo"),
        .question = readText(params, "question", ""),
        .confirmLabel = "Confirm",
        .declineLabel = "Decline",
        .confirmed = write({{"confirmed", true}, {"via", via}, {"language", kLanguage}}),
        .declined = write({{"confirmed", false}, {"via", via}, {"language", kLanguage}}),
        .closed = write({{"message", "The person closed the confirm screen."}, {"code", "cancelled"}}),
        .onConfirm = {},
    };
    NativeDemoScreen::open(services, screen, std::move(content));
}

// The purchase screen of the fake store, which asks the person to buy the product and charges nothing.
void NativeDemoDesktop::openPurchase(std::uint64_t screen, const Json& params) {
    const std::string id = readText(params, "productId", "");
    const NativeDemoStore::Product* product = NativeDemoStore::findProduct(id);
    if (product == nullptr) {
        services.finishScreen(screen, false, write({{"message", "The store has no product \"" + id + "\"."}, {"code", "unknownProduct"}}));
        return;
    }

    const std::string transaction = store.newTransaction();
    store.beginPurchase(*product, transaction);
    // clang-format off
    NativeDemoScreen::Content content{
        .title = std::string(product->title),
        .question = std::string(product->description) + " This purchase is a simulation, and nothing is charged.",
        .confirmLabel = "Buy for " + std::string(product->price) + " USD",
        .declineLabel = "Cancel",
        .confirmed = write({{"productId", product->id}, {"transactionId", transaction}, {"receipt", "receipt-" + transaction}, {"language", kLanguage}}),
        .declined = std::nullopt,
        .closed = write({{"message", "The person cancelled the purchase."}, {"code", "cancelled"}}),
        .onConfirm = [this] { purchased(); },
    };
    // clang-format on
    NativeDemoScreen::open(services, screen, std::move(content));
}

void NativeDemoDesktop::openInterstitial(std::uint64_t screen, const Json&) {
    NativeDemoScreen::Content content{
        .title = "Demo ad",
        .question = "A fake full-screen ad of the demo plugin, which covers the app until it closes.",
        .confirmLabel = "Continue to the app",
        .declineLabel = std::nullopt,
        .confirmed = write({{"closed", true}, {"language", kLanguage}}),
        .declined = std::nullopt,
        .closed = write({{"message", "The person closed the ad."}, {"code", "cancelled"}}),
        .onConfirm = {},
    };
    NativeDemoScreen::open(services, screen, std::move(content));
}

void NativeDemoDesktop::openRewarded(std::uint64_t screen, const Json&) {
    // clang-format off
    NativeDemoScreen::Content content{
        .title = "Demo rewarded ad",
        .question = "Watch this fake ad to the end to earn 50 coins.",
        .confirmLabel = "Watch to the end",
        .declineLabel = "Skip",
        .confirmed = write({{"rewarded", true}, {"amount", 50}, {"currency", "coins"}, {"language", kLanguage}}),
        .declined = write({{"rewarded", false}, {"amount", 0}, {"currency", "coins"}, {"language", kLanguage}}),
        .closed = write({{"message", "The person closed the ad."}, {"code", "cancelled"}}),
        .onConfirm = [this] { rewarded(); },
    };
    // clang-format on
    NativeDemoScreen::open(services, screen, std::move(content));
}

// The sign-in screen of the fake account, which signs in one account without a password or the network.
void NativeDemoDesktop::openSignIn(std::uint64_t screen, const Json&) {
    const std::string token = store.newTransaction();
    store.beginSignIn(token);
    // clang-format off
    NativeDemoScreen::Content content{
        .title = "Sign in to the demo",
        .question = "Sign in with a fake account. No password and no network take part.",
        .confirmLabel = "Sign in as Ana Souza",
        .declineLabel = "Cancel",
        .confirmed = write(describeAccount(token)),
        .declined = std::nullopt,
        .closed = write({{"message", "The person cancelled the sign-in."}, {"code", "cancelled"}}),
        .onConfirm = [this] { signedIn(); },
    };
    // clang-format on
    NativeDemoScreen::open(services, screen, std::move(content));
}

std::string NativeDemoDesktop::write(const Json& value) {
    return value.dump(-1, ' ', false, Json::error_handler_t::replace);
}

std::optional<double> NativeDemoDesktop::readNumber(const Json& params, const char* key) {
    const auto found = params.find(key);
    if (!params.is_object() || found == params.end() || !found->is_number()) {
        return std::nullopt;
    }
    return found->get<double>();
}

std::string NativeDemoDesktop::readText(const Json& params, const char* key, std::string_view fallback) {
    const auto found = params.find(key);
    if (!params.is_object() || found == params.end() || !found->is_string()) {
        return std::string(fallback);
    }
    return found->get<std::string>();
}

std::string_view NativeDemoDesktop::view(HaylenString value) noexcept {
    return {value.data, value.size};
}

HaylenResult NativeDemoDesktop::fail(HaylenError* error, std::string_view message) noexcept {
    if (error != nullptr && error->write != nullptr) {
        error->write(error->user, {message.data(), message.size()}, {});
    }

    return HAYLEN_RESULT_FAILED;
}

void NativeDemoDesktop::succeed(std::uint64_t call, const Json& result, std::span<const HaylenBytes> buffers) const {
    services.resolve(call, true, write(result), buffers);
}

void NativeDemoDesktop::fail(std::uint64_t call, std::string_view message, std::string_view code) const {
    services.resolve(call, false, write({{"message", message}, {"code", code}}));
}

void NativeDemoDesktop::failUnsupported(std::uint64_t call, std::string_view message) const {
    services.resolve(call, false, write({{"message", message}, {"code", "unsupported"}, {"data", {{"language", kLanguage}}}}));
}

void NativeDemoDesktop::emit(std::string_view event, const Json& payload, bool retain, bool batched) const {
    services.emit(event, write(payload), retain, batched);
}

unsigned NativeDemoDesktop::restart(Work work) {
    return generations[static_cast<std::size_t>(work)].fetch_add(1) + 1;
}

bool NativeDemoDesktop::isCurrent(Work work, unsigned generation) const {
    return generations[static_cast<std::size_t>(work)].load() == generation;
}

void NativeDemoDesktop::echo(const Call& call) {
    const auto value = call.params.find("value");
    const bool given = call.params.is_object() && value != call.params.end();
    succeed(call.id, {{"echo", given ? *value : Json(nullptr)}, {"thread", "frame"}, {"language", kLanguage}});
}

// Answers with the bytes it received, which stay valid while the handler runs, since `resolve` copies them.
void NativeDemoDesktop::echoBytes(const Call& call) {
    if (call.buffers.empty()) {
        fail(call.id, "The method \"echoBytes\" needs bytes.", "invalidParams");
        return;
    }
    succeed(call.id, {{"data", {{"$bytes", 0}}}, {"size", call.buffers[0].size}, {"thread", "frame"}, {"language", kLanguage}}, call.buffers.first(1));
}

// Draws the picture natively and answers with it as the bytes of a PNG file.
void NativeDemoDesktop::generatedImage(const Call& call) {
    const double width = readNumber(call.params, "width").value_or(0);
    const double height = readNumber(call.params, "height").value_or(0);
    if (width < 1 || height < 1 || width > kMaxFrameSide || height > kMaxFrameSide) {
        fail(call.id, "The method \"generatedImage\" needs a width and a height from 1 to 2048.", "invalidParams");
        return;
    }

    const auto columns = static_cast<int>(width);
    const auto rows = static_cast<int>(height);
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows) * 4);
    NativeDemoPicture::drawIsland(pixels, columns, rows, 0, false);
    const std::vector<std::uint8_t> png = NativeDemoPng::encode(pixels, columns, rows);
    const HaylenBytes buffer{.data = png.data(), .size = png.size()};
    succeed(call.id, {{"png", {{"$bytes", 0}}}, {"width", columns}, {"height", rows}, {"drawnWith", "a PNG encoder in C++"}, {"language", kLanguage}}, std::span(&buffer, 1));
}

// Answers with a frame of RGBA pixels in a data view that the part allocates, so the app uploads it into a texture without a copy. The reference of the part goes back once the engine took its own from the answer.
void NativeDemoDesktop::captureFrame(const Call& call) {
    const double width = readNumber(call.params, "width").value_or(0);
    const double height = readNumber(call.params, "height").value_or(0);
    if (width < 1 || height < 1 || width > kMaxFrameSide || height > kMaxFrameSide) {
        fail(call.id, "The method \"captureFrame\" needs a width and a height from 1 to 2048.", "invalidParams");
        return;
    }

    const auto columns = static_cast<int>(width);
    const auto rows = static_cast<int>(height);
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows) * 4);
    varn_dataview* frame = services.allocateView(pixels.size());
    if (frame == nullptr) {
        fail(call.id, "The frame could not be allocated.", "outOfMemory");
        return;
    }

    const unsigned index = ++capturedFrames;
    NativeDemoPicture::fillCameraFrame(pixels, columns, rows, index);
    services.writeView(frame, 0, std::as_bytes(std::span(pixels)));
    const Json token = Json::parse(services.getToken(frame), nullptr, false);
    succeed(call.id, {{"frame", token}, {"width", columns}, {"height", rows}, {"index", index}, {"language", kLanguage}});
    services.releaseView(frame);
}

// Reads the view of the parameters, answers with the sum of its bytes, and writes a mark into its first bytes that the app reads back from the same memory.
void NativeDemoDesktop::checksumView(const Call& call) {
    const auto token = call.params.find("view");
    const bool given = call.params.is_object() && token != call.params.end() && token->is_object();
    varn_dataview* shared = given ? findView(call, *token) : nullptr;
    if (shared == nullptr) {
        fail(call.id, "The method \"checksumView\" needs a data view.", "invalidParams");
        return;
    }

    const std::span<const std::uint8_t> bytes = services.readView(shared);
    std::uint32_t checksum = 0;
    for (const std::uint8_t byte : bytes) {
        checksum += byte;
    }

    constexpr std::string_view mark = "NATIVE";
    if (bytes.size() >= mark.size()) {
        services.writeView(shared, 0, std::as_bytes(std::span(mark)));
    }
    succeed(call.id, {{"checksum", checksum}, {"size", bytes.size()}, {"mark", mark}, {"language", kLanguage}});
}

// The view among the views of the call whose token names the same view as the token of the parameters.
varn_dataview* NativeDemoDesktop::findView(const Call& call, const Json& token) const {
    const auto id = token.find("$view");
    if (id == token.end()) {
        return nullptr;
    }

    for (varn_dataview* candidate : call.views) {
        const Json named = Json::parse(services.getToken(candidate), nullptr, false);
        if (named.is_object() && named.value("$view", Json()) == *id) {
            return candidate;
        }
    }
    return nullptr;
}

void NativeDemoDesktop::startVideo(const Call& call) {
    const unsigned generation = restart(Work::Video);
    const std::optional<HaylenObject> stream = services.openVideo("island", HAYLEN_PLATFORM_STREAMS_PIXEL_FORMAT_BGRA8, NativeDemoPicture::kVideoWidth, NativeDemoPicture::kVideoHeight);
    if (!stream) {
        fail(call.id, "The video stream could not open.", "streamFailed");
        return;
    }

    // The video hands its frames over in buffers of the GPU of the app where the system makes them, and the answer names their kind or why there are none.
    std::shared_ptr<NativeDemoGpuFrames> frames;
    std::string buffers;
    try {
        frames = std::make_shared<NativeDemoGpuFrames>(services.getGpuAdapter(), NativeDemoPicture::kVideoWidth, NativeDemoPicture::kVideoHeight);
        buffers = kBufferKinds.at(frames->getKind());
    } catch (const std::runtime_error& failure) {
        buffers = failure.what();
    }

    std::thread(&NativeDemoDesktop::playVideo, this, generation, *stream, frames).detach();
    succeed(call.id, {{"width", NativeDemoPicture::kVideoWidth}, {"height", NativeDemoPicture::kVideoHeight}, {"fps", NativeDemoPicture::kFramesPerSecond}, {"format", "BGRA"}, {"thread", "a thread of the part"}, {"buffers", buffers}, {"language", kLanguage}});
}

void NativeDemoDesktop::stopVideo(const Call& call) {
    restart(Work::Video);
    succeed(call.id, nullptr);
}

void NativeDemoDesktop::startTone(const Call& call) {
    const unsigned generation = restart(Work::Tone);
    const double frequency = readNumber(call.params, "frequency").value_or(440);
    const std::optional<HaylenObject> stream = services.openAudio("tone", kToneRate, 1, HAYLEN_PLATFORM_STREAMS_SAMPLE_FORMAT_INT16, kToneRate);
    if (!stream) {
        fail(call.id, "The audio stream could not open.", "streamFailed");
        return;
    }

    std::thread(&NativeDemoDesktop::playTone, this, generation, *stream, frequency).detach();
    succeed(call.id, {{"frequency", frequency}, {"sampleRate", kToneRate}, {"channels", 1}, {"format", "int16"}, {"language", kLanguage}});
}

void NativeDemoDesktop::stopTone(const Call& call) {
    restart(Work::Tone);
    succeed(call.id, nullptr);
}

void NativeDemoDesktop::burst(const Call& call) {
    const unsigned generation = restart(Work::Burst);
    const auto count = static_cast<int>(readNumber(call.params, "count").value_or(100));
    const auto limit = static_cast<int>(readNumber(call.params, "ticks").value_or(30));
    // clang-format off
    std::thread([this, generation, count, limit] { sendBursts(generation, count, limit); }).detach();
    // clang-format on
    succeed(call.id, {{"count", count}, {"ticks", limit}, {"language", kLanguage}});
}

void NativeDemoDesktop::compute(const Call& call) {
    const std::optional<double> limit = readNumber(call.params, "limit");
    if (!limit) {
        fail(call.id, "The method \"compute\" needs a limit.", "invalidParams");
        return;
    }
    const auto bound = static_cast<long long>(*limit);
    const std::uint64_t id = call.id;
    // clang-format off
    std::thread([this, id, bound] { countPrimes(id, bound); }).detach();
    // clang-format on
}

void NativeDemoDesktop::failOnPurpose(const Call& call) {
    services.resolve(call.id, false, write({{"message", "The native demo failed on purpose."}, {"code", "demoFailure"}, {"data", {{"reason", "requested"}, {"language", kLanguage}}}}));
}

// The call never answers by itself, so only a cancel or a timeout of the app ends it, which `cancelCall` reports.
void NativeDemoDesktop::wait(const Call& call) {
    if (waits.size() >= kMaxWaits) {
        fail(call.id, "Too many waits are pending.", "busy");
        return;
    }
    const auto token = call.params.find("token");
    const bool given = call.params.is_object() && token != call.params.end();
    waits.push_back({.call = call.id, .token = given ? *token : Json(nullptr)});
}

void NativeDemoDesktop::ticks(const Call& call) {
    const auto enabled = call.params.find("enabled");
    const std::optional<double> interval = readNumber(call.params, "interval");
    if (!call.params.is_object() || enabled == call.params.end() || !enabled->is_boolean() || !interval) {
        fail(call.id, "The method \"ticks\" needs \"enabled\" and \"interval\".", "invalidParams");
        return;
    }

    const unsigned generation = restart(Work::Ticks);
    const bool starts = enabled->get<bool>();
    const double seconds = *interval;
    if (starts) {
        // clang-format off
        std::thread([this, generation, seconds] { sendTicks(generation, seconds); }).detach();
        // clang-format on
    }
    succeed(call.id, {{"enabled", starts}, {"interval", seconds}});
}

// Every app that loads the Lua API sends `start`. The part stops the ticks, the streams and the bursts that an earlier app of the process left running and hands the new app the error that stopped the earlier one.
void NativeDemoDesktop::startApp(const Call& call) {
    for (const Work work : {Work::Ticks, Work::Video, Work::Tone, Work::Burst}) {
        restart(work);
    }
    if (lastError) {
        services.emit("native-demo.lastError", *lastError, true);
        lastError.reset();
    }
    succeed(call.id, nullptr);
}

void NativeDemoDesktop::products(const Call& call) {
    Json listed = Json::array();
    for (const NativeDemoStore::Product& product : NativeDemoStore::kProducts) {
        listed.push_back({{"id", product.id}, {"title", product.title}, {"description", product.description}, {"price", product.price}, {"currency", "USD"}, {"kind", product.keeps ? "nonConsumable" : "consumable"}});
    }
    succeed(call.id, listed);
}

// Answers the products that stay bought and tells the app of each one as restored.
void NativeDemoDesktop::restorePurchases(const Call& call) {
    Json restored = Json::array();
    for (const NativeDemoStore::Purchase& purchase : store.getKeptPurchases()) {
        emit("native-demo.purchaseUpdated", {{"productId", purchase.productId}, {"transactionId", purchase.transactionId}, {"state", "restored"}, {"language", kLanguage}});
        restored.push_back({{"productId", purchase.productId}, {"transactionId", purchase.transactionId}});
    }
    succeed(call.id, restored);
}

void NativeDemoDesktop::currentUser(const Call& call) {
    const std::optional<std::string> token = store.getToken();
    succeed(call.id, token ? describeAccount(*token) : Json(nullptr));
}

void NativeDemoDesktop::signOut(const Call& call) {
    store.signOut();
    emit("native-demo.userChanged", nullptr);
    succeed(call.id, nullptr);
}

// Opens another app through the shell of the system: the settings where the system has a link to them, and a new message of the mail app. The desktops have no map app that every system knows, besides the one of macOS.
void NativeDemoDesktop::openApp(const Call& call) {
    const std::string kind = readText(call.params, "kind", "");
    std::string url;
    if (kind == "mail") {
        url = "mailto:demo@example.com?subject=Native%20Demo";
    }
#if defined(_WIN32)
    if (kind == "settings") {
        url = "ms-settings:";
    }
#elif defined(__APPLE__)
    if (kind == "settings") {
        url = "x-apple.systempreferences:";
    }
    if (kind == "maps") {
        url = "maps://?ll=-22.9519,-43.2105";
    }
#endif
    if (url.empty()) {
        failUnsupported(call.id, "This desktop has no app that every system opens for \"" + kind + "\".");
        return;
    }

    // The shell of Windows takes the url at once, while the other systems wait for their opener on a thread of the part.
#if defined(_WIN32)
    runOpener(call.id, url);
#else
    const std::uint64_t id = call.id;
    // clang-format off
    std::thread([this, id, url] { runOpener(id, url); }).detach();
    // clang-format on
#endif
}

// Pushes a frame of the picture into the video stream 30 times per second, with the seconds since the start as its timestamp, in a buffer of the GPU once the graphics API of the app samples it, which skips a frame while the engine holds every buffer, and as pixels before.
void NativeDemoDesktop::playVideo(unsigned generation, HaylenObject stream, std::shared_ptr<NativeDemoGpuFrames> frames) const {
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(NativeDemoPicture::kVideoWidth) * NativeDemoPicture::kVideoHeight * 4);
    const auto started = std::chrono::steady_clock::now();
    for (int frame = 0; isCurrent(Work::Video, generation); ++frame) {
        NativeDemoPicture::drawIsland(pixels, NativeDemoPicture::kVideoWidth, NativeDemoPicture::kVideoHeight, frame, true);
        const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - started;
        if (frames && NativeDemoServices::importsGpuFrames(stream, frames->getKind())) {
            static_cast<void>(frames->push(stream, pixels, elapsed.count()));
        } else {
            NativeDemoServices::pushVideo(stream, pixels, NativeDemoPicture::kVideoWidth, NativeDemoPicture::kVideoHeight, NativeDemoPicture::kVideoWidth * 4, elapsed.count());
        }

        std::this_thread::sleep_until(started + std::chrono::duration<double>(static_cast<double>(frame + 1) / NativeDemoPicture::kFramesPerSecond));
    }
}

// Synthesizes a sine wave a tenth of a second ahead of the clock, so the voice that plays it never runs dry, while the ring of the stream drops what does not fit when no voice plays it.
void NativeDemoDesktop::playTone(unsigned generation, HaylenObject stream, double frequency) const {
    std::array<std::int16_t, kToneBlock> samples{};
    const double step = 2.0 * std::numbers::pi * frequency / kToneRate;
    const auto started = std::chrono::steady_clock::now();
    double phase = 0.0;
    double written = 0.0;
    while (isCurrent(Work::Tone, generation)) {
        const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - started;
        while (written < (elapsed.count() + 0.1) * kToneRate) {
            for (std::int16_t& sample : samples) {
                sample = static_cast<std::int16_t>(std::sin(phase) * 0.3 * 32767.0);
                phase = std::fmod(phase + step, 2.0 * std::numbers::pi);
            }
            NativeDemoServices::pushAudio(stream, samples);
            written += kToneBlock;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}

// Sends `count` batched events 30 times per second for `limit` ticks, which reach the app as one list per frame, and then `burstDone`.
void NativeDemoDesktop::sendBursts(unsigned generation, int count, int limit) const {
    const auto started = std::chrono::steady_clock::now();
    for (int tick = 0; tick < limit; ++tick) {
        if (!isCurrent(Work::Burst, generation)) {
            return;
        }
        for (int index = 0; index < count; ++index) {
            emit("native-demo.burst", {{"tick", tick}, {"index", index}, {"language", kLanguage}}, false, true);
        }
        std::this_thread::sleep_until(started + std::chrono::duration<double>(static_cast<double>(tick + 1) / kBurstsPerSecond));
    }
    emit("native-demo.burstDone", {{"events", count * limit}, {"ticks", limit}, {"language", kLanguage}});
}

void NativeDemoDesktop::sendTicks(unsigned generation, double seconds) const {
    const auto interval = std::chrono::duration<double>(seconds);
    for (int count = 1;; ++count) {
        std::this_thread::sleep_for(interval);
        if (!isCurrent(Work::Ticks, generation)) {
            return;
        }
        emit("native-demo.tick", {{"count", count}, {"thread", "background"}, {"language", kLanguage}});
    }
}

void NativeDemoDesktop::countPrimes(std::uint64_t call, long long limit) const {
    std::vector<bool> composite(static_cast<std::size_t>(std::max(limit, 0LL)));
    long long count = 0;
    for (long long number = 2; number < limit; ++number) {
        if (composite[static_cast<std::size_t>(number)]) {
            continue;
        }
        ++count;
        for (long long multiple = number * number; multiple < limit; multiple += number) {
            composite[static_cast<std::size_t>(multiple)] = true;
        }
    }
    succeed(call, {{"primes", count}, {"thread", "background"}, {"detail", "a thread of the part"}, {"language", kLanguage}});
}

// Hands the url to the opener of the system, waits for it to take the url over, and answers whether it did.
void NativeDemoDesktop::runOpener(std::uint64_t call, const std::string& url) const {
#if defined(_WIN32)
    const bool opened = reinterpret_cast<INT_PTR>(ShellExecuteA(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
    succeed(call, {{"opened", opened}, {"language", kLanguage}});
#else
#if defined(__APPLE__)
    std::string opener = "open";
    char** environment = *_NSGetEnviron();
#else
    std::string opener = "xdg-open";
    char** environment = environ;
#endif
    std::string address = url;
    std::array<char*, 3> arguments{opener.data(), address.data(), nullptr};
    pid_t child = 0;
    int status = 1;
    const bool spawned = posix_spawnp(&child, opener.c_str(), nullptr, nullptr, arguments.data(), environment) == 0;
    const bool opened = spawned && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
    succeed(call, {{"opened", opened}, {"language", kLanguage}});
#endif
}

void NativeDemoDesktop::purchased() {
    const NativeDemoStore::Purchase purchase = store.completePurchase();
    emit("native-demo.purchaseUpdated", {{"productId", purchase.productId}, {"transactionId", purchase.transactionId}, {"state", "purchased"}, {"language", kLanguage}});
}

void NativeDemoDesktop::signedIn() {
    const std::string token = store.completeSignIn();
    emit("native-demo.userChanged", describeAccount(token));
}

void NativeDemoDesktop::rewarded() const {
    emit("native-demo.adRewarded", {{"amount", 50}, {"currency", "coins"}, {"language", kLanguage}});
}

NativeDemoDesktop::Json NativeDemoDesktop::describeAccount(std::string_view token) {
    return {{"userId", "demo-ana"}, {"name", "Ana Souza"}, {"email", "ana@example.com"}, {"token", token}, {"language", kLanguage}};
}

} // namespace native_demo
