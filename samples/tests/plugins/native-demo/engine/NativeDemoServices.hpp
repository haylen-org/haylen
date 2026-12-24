#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include <haylen/contract/HaylenContract.h>
#include <haylen/contract/c/HaylenCore.h>
#include <haylen/contract/c/HaylenGpu.h>
#include <haylen/contract/c/HaylenPlatform.h>

namespace native_demo_plugin {

// The services of the contract that the engine part of Native Demo reaches besides the network: the type registry and the events, the answers, events and ends of screens of `haylen.platform.NativeReplies`, the handlers, openers and makers of native views that it adds, its video and audio streams, its data views and the window of the app. The answers, events and ends of screens belong to the process, so a copy of the services outlives the engine that found them, as the screen that an app opened does, until the process part of the plugin stops.
class NativeDemoServices final {
  public:
    // A handler of every method of the part and an opener of every screen of the part, which `start` adds under the owner of the part.
    struct Parts {
        HaylenObject handler;
        HaylenObject opener;
    };

    // The error that stopped an app, as the event `AppErrorRaised` of the engine describes it.
    struct AppError {
        std::string message;
        std::string file;
        std::int64_t line = 0;
    };

    static constexpr std::size_t kRequirementCount = 13;

    // Fills the requirements of the services with the places where the engine writes their providers.
    void require(std::span<HaylenServiceRequirement, kRequirementCount> requirements);

    [[nodiscard]] HaylenObject getTypes() const noexcept {
        return types;
    }

    // Finds whether a native part of the plugin in the language of the platform answers its calls, such as its Swift part in the macOS app.
    HaylenResult findPlatformPart(bool& found, HaylenError* error) const;

    // The owner of what the part adds, which ends when the engine stops the part.
    [[nodiscard]] HaylenOwner getOwner() const noexcept {
        return owner;
    }

    // Makes the owner of what the part adds, which ends when the engine stops the part.
    HaylenResult start(HaylenError* error);

    // Ends the owner, and does nothing without one.
    void stop();

    // Adds the handler for each method and the opener for each screen under the owner of the part.
    HaylenResult add(std::span<const std::string_view> methods, std::span<const std::string_view> screens, Parts parts, HaylenError* error) const;

    // Adds the maker of a native view of the plugin under the owner of the part, where the platform shows the native views of engine parts, and does nothing elsewhere.
    HaylenResult addViewMaker(std::string_view view, HaylenObject maker, HaylenError* error) const;

    // Listens under the owner of the part to the errors that stop the app, which `readError` reads in the listener on the frame thread.
    HaylenResult listenToErrors(HaylenCallback listener, HaylenError* error);

    // The error of the event, which throws `std::runtime_error` with the sentence of the engine when it reads none.
    [[nodiscard]] AppError readError(const HaylenStruct* arguments) const;

    // Answers a call from any thread. No caller hears a failure of an answer, an event or the end of a screen, so it goes to the log of the engine.
    void resolve(std::uint64_t call, bool ok, std::string_view json, std::span<const HaylenBytes> buffers = {}) const;

    // Sends an event, which a retained event also keeps for the next app while no app runs.
    void emit(std::string_view event, std::string_view json, bool retain = false, bool batched = false) const;
    void finishScreen(std::uint64_t screen, bool ok, std::string_view json) const;

    // Writes a failure that no caller hears to the log of the engine.
    void logError(std::string_view message) const noexcept;

    // The native handles of the window of the app, whose system is none before it opens.
    [[nodiscard]] HaylenPlatformNativeHandlesHandles getWindow() const;

    // The GPU of the app as the native handles of its graphics device name it, on which the part makes the buffers of its video, or 0 without a device, on the frame thread.
    [[nodiscard]] std::uint64_t getGpuAdapter() const;

    // The streams and the views throw `std::runtime_error` with the sentence of the engine when it refuses a call.
    [[nodiscard]] HaylenObject openVideo(std::string_view name, std::uint32_t format, std::uint32_t width, std::uint32_t height) const;
    [[nodiscard]] HaylenObject openAudio(std::string_view name, std::uint32_t sampleRate, std::uint32_t channels, std::uint32_t format, std::uint32_t capacity) const;
    static void pushVideo(HaylenObject stream, std::span<const std::uint8_t> pixels, std::uint32_t width, std::uint32_t height, std::uint32_t stride, double timestamp);

    // Whether the graphics API of the app samples frames of BGRA8 in buffers of the kind without a copy, which stays `false` until the app drew the stream.
    [[nodiscard]] static bool importsGpuFrames(HaylenObject stream, std::uint32_t kind);
    static void pushAudio(HaylenObject stream, std::span<const std::int16_t> samples);

    // A new view of `size` bytes with one reference of the part, or nothing when the memory ran out.
    [[nodiscard]] varn_dataview* allocateView(std::uint64_t size) const;
    void releaseView(varn_dataview* view) const;
    [[nodiscard]] std::span<const std::uint8_t> readView(varn_dataview* view) const;
    void writeView(varn_dataview* view, std::uint64_t offset, std::span<const std::byte> bytes) const;

    // The JSON text of the token that names the view in an answer or an event, on the frame thread.
    [[nodiscard]] std::string getToken(varn_dataview* view) const;

  private:
    [[nodiscard]] static HaylenString text(std::string_view value) noexcept;
    [[nodiscard]] HaylenVariant readProperty(HaylenInstance event, std::uint32_t property) const;
    [[nodiscard]] std::string readText(HaylenInstance event, std::uint32_t property) const;
    void logFailure(HaylenResult result, std::string_view message) const noexcept;

    HaylenObject types{};
    HaylenObject events{};
    HaylenObject lifetimes{};
    HaylenObject handlers{};
    HaylenObject openers{};
    HaylenObject replies{};
    HaylenObject streams{};
    HaylenObject views{};
    HaylenObject handles{};
    HaylenObject calls{};
    HaylenObject viewMakers{};
    HaylenObject gpu{};
    HaylenObject log{};
    HaylenOwner owner = 0;
    std::array<std::uint32_t, 3> errorProperties{};
};

} // namespace native_demo_plugin
