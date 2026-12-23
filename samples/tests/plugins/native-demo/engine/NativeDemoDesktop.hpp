#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "NativeDemoGpuFrames.hpp"
#include "NativeDemoServices.hpp"
#include "NativeDemoStore.hpp"
#include "NativeDemoViews.hpp"

namespace native_demo {

// The desktop half of the engine part of Native Demo, built on the standard library and the threads of each system, which answers the methods and opens the screens of the plugin on macOS, Windows and Linux wherever no native part of the plugin in the language of the platform answers them, such as in the desktop player and in the Windows and Linux apps. It adds its handlers and openers through the contract, sends its events, pushes its video and audio streams, opens its screens over the window of the app and hears the errors that stop the app. Its handlers, their cancels, its openers and its listener run on the frame thread, and its threads only send events, answer calls, end screens and push frames and samples.
// The desktops show the views of engine parts only inside the `nativeView` nodes of the GUIs, which `NativeDemoViews` makes on Windows and Linux, so the banner, the covering native screen and the map, which a plugin places over the app, fail with the code `unsupported`, and so do the file picker and the share sheet, which the desktop systems offer through no shared API, the camera, the microphone and the location, whose desktop APIs differ on each system, and `parameters`, which the Lua API of the plugin answers. The confirm screen, the fake store, the fake ads and the fake sign-in are windows of their own, which `NativeDemoScreen` opens over the window of the app, and the other apps open through the shell of each system.
class NativeDemoDesktop final {
  public:
    explicit NativeDemoDesktop(NativeDemoServices& contract);

    // Adds the handlers, the openers and the listener of errors unless a native part of the platform answers the plugin, and sends `loaded` retained, so the first listener of the app receives it however late it connects.
    HaylenResult start(HaylenError* error);

  private:
    using Json = nlohmann::json;

    // The work that runs on threads of the part, each with a generation that a new start, or stopping, raises, which ends the older threads when they wake up.
    enum class Work { Ticks, Video, Tone, Burst };

    // A call of the app with its parameters and the buffers and views they refer to, which stay valid while the handler runs.
    struct Call {
        std::uint64_t id;
        const Json& params;
        std::span<const HaylenBytes> buffers;
        std::span<varn_dataview* const> views;
    };

    // A call of `wait`, which only a cancel or a timeout of the app ends.
    struct Wait {
        std::uint64_t call;
        Json token;
    };

    using Handler = void (NativeDemoDesktop::*)(const Call& call);
    using Opener = void (NativeDemoDesktop::*)(std::uint64_t screen, const Json& params);

    static constexpr std::string_view kPrefix = "native-demo.";
    static constexpr std::string_view kLanguage = "C++";
#if defined(_WIN32)
    static constexpr std::string_view kPlatform = "windows";
#elif defined(__APPLE__)
    static constexpr std::string_view kPlatform = "macos";
#else
    static constexpr std::string_view kPlatform = "linux";
#endif
    static constexpr std::size_t kMaxWaits = 32;

    // The names of the kinds of buffers of the video, in the order of `HaylenGpuFrameKind`.
    static constexpr std::array<std::string_view, 6> kBufferKinds{"pixelBuffer", "ioSurface", "hardwareBuffer", "videoFrame", "sharedHandle", "dmaBuf"};
    static constexpr int kMaxFrameSide = 2048;

    // The tone of the audio stream, 16-bit mono samples a tenth of a second ahead of the clock.
    static constexpr int kToneRate = 44100;
    static constexpr int kToneBlock = 441;
    static constexpr int kBurstsPerSecond = 30;

    static const std::array<std::pair<std::string_view, Handler>, 20> kHandlers;
    static const std::array<std::pair<std::string_view, std::string_view>, 17> kUnsupported;
    static const std::array<std::pair<std::string_view, Opener>, 5> kScreens;
    static const HaylenPlatformBridgeHandlerTable kHandlerTable;
    static const HaylenPlatformScreenOpenerTable kOpenerTable;

    static HaylenResult handleCall(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error);
    static void cancelCall(void* self, std::uint64_t id);
    static HaylenResult openScreen(void* self, const HaylenPlatformScreensRequest* request, HaylenError* error);
    static void cancelScreen(void* self, std::uint64_t id);
    static HaylenResult hearError(void* user, const HaylenStruct* arguments, HaylenError* error);

    // The JSON of a value, with bytes that are not UTF-8 replaced, since the text crosses into the engine.
    [[nodiscard]] static std::string write(const Json& value);
    [[nodiscard]] static std::optional<double> readNumber(const Json& params, const char* key);
    [[nodiscard]] static std::string readText(const Json& params, const char* key, std::string_view fallback);
    [[nodiscard]] static std::string_view view(HaylenString value) noexcept;
    static HaylenResult fail(HaylenError* error, std::string_view message) noexcept;

    HaylenResult add(HaylenError* error);

    void succeed(std::uint64_t call, const Json& result, std::span<const HaylenBytes> buffers = {}) const;
    void fail(std::uint64_t call, std::string_view message, std::string_view code) const;
    void failUnsupported(std::uint64_t call, std::string_view message) const;
    void emit(std::string_view event, const Json& payload, bool retain = false, bool batched = false) const;

    // Raises the generation of the work, which ends the threads of the earlier generation, and returns the new one.
    unsigned restart(Work work);
    [[nodiscard]] bool isCurrent(Work work, unsigned generation) const;

    void echo(const Call& call);
    void echoBytes(const Call& call);
    void generatedImage(const Call& call);
    void captureFrame(const Call& call);
    void checksumView(const Call& call);
    void startVideo(const Call& call);
    void stopVideo(const Call& call);
    void startTone(const Call& call);
    void stopTone(const Call& call);
    void burst(const Call& call);
    void compute(const Call& call);
    void failOnPurpose(const Call& call);
    void wait(const Call& call);
    void ticks(const Call& call);
    void startApp(const Call& call);
    void products(const Call& call);
    void restorePurchases(const Call& call);
    void currentUser(const Call& call);
    void signOut(const Call& call);
    void openApp(const Call& call);

    void openConfirm(std::uint64_t screen, const Json& params);
    void openPurchase(std::uint64_t screen, const Json& params);
    void openInterstitial(std::uint64_t screen, const Json& params);
    void openRewarded(std::uint64_t screen, const Json& params);
    void openSignIn(std::uint64_t screen, const Json& params);

    [[nodiscard]] varn_dataview* findView(const Call& call, const Json& token) const;

    void playVideo(unsigned generation, HaylenObject stream, std::shared_ptr<NativeDemoGpuFrames> frames) const;
    void playTone(unsigned generation, HaylenObject stream, double frequency) const;
    void sendBursts(unsigned generation, int count, int limit) const;
    void sendTicks(unsigned generation, double seconds) const;
    void countPrimes(std::uint64_t call, long long limit) const;
    void runOpener(std::uint64_t call, const std::string& url) const;

    // The screens of the fake store, account and ads tell the app what the person confirmed.
    void purchased();
    void signedIn();
    void rewarded() const;

    [[nodiscard]] static Json describeAccount(std::string_view token);

    NativeDemoServices& services;
    std::vector<std::string> methods;
    std::array<std::atomic<unsigned>, 4> generations{};
    std::vector<Wait> waits;
    std::optional<std::string> lastError;
    unsigned capturedFrames = 0;
    NativeDemoStore store;
    NativeDemoViews views{services};
};

} // namespace native_demo
