#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <haylen/contract/HaylenContract.h>
#include <haylen/contract/c/HaylenCore.h>
#include <haylen/contract/c/HaylenPlatform.h>
#include <nlohmann/json.hpp>

namespace native_test_plugin {

// The engine part of the plugin `native-test`, which works through the services of the contract alone: bridge handlers that answer from threads of their own, byte buffers, batched and retained events, video and audio streams, a screen, the window of the app, covers and the errors that stop apps. The engine tests add it to the engines they play, and the test project links it into its apps and loads it into the players. Every engine runs a part of its own. Its handlers, its screen and its listener run on the frame thread, and its threads, which end before the engine stopped the part, only answer calls, send events, end the screen and push frames and samples.
class NativeTestPlugin final {
  public:
    // Fills the definition of the plugin, which the entry `haylen_plugin_native_test` forwards to and the engine tests hand the plugin set.
    static HaylenResult define(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

    // Pushes a frame of `width` by `height` pixels into the video stream `pattern` of `native-test` from a thread of the part. The stream is BGRA, every pixel holds blue, green and red from the seed and an opaque alpha, and every row carries four bytes of padding.
    void pushFrameLater(std::int32_t width, std::int32_t height, std::int32_t seed);

    // Pushes `count` 16-bit samples of the value into the audio stream `tone` of `native-test`, mono at 8000 Hz, from a thread of the part.
    void pushToneLater(std::int32_t count, std::int32_t value);

    // Tells whether the engine refuses to open the streams of `native-test` again with another format.
    [[nodiscard]] bool isReopenRefused() const;

    // Ends the open panel with a result from a thread of the part, the way a native window ends when its user closes it.
    void closeScreenLater();

    // Returns the window of the app that the native handles of the platform hand the part, or 0 on a platform without a window of the system.
    [[nodiscard]] std::uint64_t getWindow() const;

    // Covers the app once more, or releases the last cover of the part.
    void setCovered(bool covered);

    // The errors that stopped apps while the part ran, and the message of the last one.
    [[nodiscard]] std::int32_t getErrorCount() const;
    [[nodiscard]] std::string getLastError() const;

  private:
    using Json = nlohmann::json;
    using Handler = void (NativeTestPlugin::*)(std::uint64_t call, const Json& params, std::span<const HaylenBytes> buffers);

    static constexpr std::string_view kId = "native-test";
    static const std::array<std::pair<std::string_view, Handler>, 5> kHandlers;
    static const HaylenPlatformBridgeHandlerTable kHandlerTable;
    static const HaylenPlatformScreenOpenerTable kOpenerTable;

    [[nodiscard]] static HaylenString text(std::string_view value) noexcept;
    [[nodiscard]] static std::string_view view(HaylenString value) noexcept;
    [[nodiscard]] static std::string write(const Json& value);
    static HaylenResult fail(HaylenError* error, std::string_view message) noexcept;

    static HaylenResult start(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stop(void* self);
    static void release(void* self);
    static HaylenResult call(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error);
    static void cancelCall(void* self, std::uint64_t id);
    static HaylenResult openScreen(void* self, const HaylenPlatformScreensRequest* request, HaylenError* error);
    static void cancelScreen(void* self, std::uint64_t id);
    static HaylenResult hearError(void* user, const HaylenStruct* arguments, HaylenError* error);

    HaylenResult addHandlers(HaylenError* error);
    HaylenResult listenToErrors(HaylenError* error);

    // Runs the work on a thread of the part, which the stop of the part waits for.
    void runLater(std::function<void()> work);

    void echo(std::uint64_t call, const Json& params, std::span<const HaylenBytes> buffers);
    void echoBytes(std::uint64_t call, const Json& params, std::span<const HaylenBytes> buffers);
    void burst(std::uint64_t call, const Json& params, std::span<const HaylenBytes> buffers);
    void failOnPurpose(std::uint64_t call, const Json& params, std::span<const HaylenBytes> buffers);
    void wait(std::uint64_t call, const Json& params, std::span<const HaylenBytes> buffers);

    void resolve(std::uint64_t call, bool ok, const Json& value, std::span<const HaylenBytes> buffers = {}) const;
    // Sends an event of the part, where a retained event also waits for the next app while no app runs.
    void emit(std::string_view event, const Json& payload, std::span<const HaylenBytes> buffers = {}, bool batched = false, bool retain = false) const;
    void finishScreen(std::uint64_t id, bool ok, const Json& value) const;
    void log(std::string_view message) const;

    void announce() const;
    void answerEcho(std::uint64_t call, const Json& params) const;
    void answerBytes(std::uint64_t call, const std::vector<std::uint8_t>& bytes) const;
    void pushFrame(std::int32_t width, std::int32_t height, std::int32_t seed) const;
    void pushTone(std::int32_t count, std::int32_t value) const;

    std::array<HaylenServiceRequirement, 10> requirements{};
    HaylenObject lifetimes{};
    HaylenObject logService{};
    HaylenObject types{};
    HaylenObject events{};
    HaylenObject handlers{};
    HaylenObject openers{};
    HaylenObject replies{};
    HaylenObject streams{};
    HaylenObject covers{};
    HaylenObject nativeHandles{};
    HaylenOwner owner{};
    std::uint32_t messageProperty = 0;
    std::uint64_t screen = 0;
    std::vector<HaylenObject> held;
    mutable std::mutex mutex;
    std::int32_t errorCount = 0;
    std::string lastError;
    std::vector<std::jthread> threads;
};

} // namespace native_test_plugin
