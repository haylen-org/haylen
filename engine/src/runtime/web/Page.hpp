#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

#include "haylen/gpu/Api.hpp"
#include "haylen/platform/Orientation.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/Window.hpp"
#include "runtime/CanvasPixels.hpp"

namespace haylen::platform::web {

// The page that hosts the web runtime, reached through the page side of `platform/web/haylen-page.js` in `Module.haylenRuntime.page`: its canvas, its fullscreen, its wake lock, the lock of the pointer, its clipboard, the screens of the browser, the lock of its orientation, its splash and its visibility. The calls that a browser may gate answer later, and the page keeps each one until the browser settled it.
class Page final {
  public:
    // Takes what hears whether the pointer that the page locked reports the raw movement of the mouse, which the page tells at every change of the lock and the runtime of the mode hands its moves.
    explicit Page(std::function<void(bool raw)> listener);

    // Returns the CSS selector of the canvas the page handed to the runtime as `Module.canvas`.
    [[nodiscard]] static std::string getCanvasSelector();

    // Puts a new canvas in the place of one that held the context of another graphics API, which gives none of this one, and returns whether the canvas takes the graphics API now, which in the Worker mode a later frame answers.
    [[nodiscard]] static bool readyCanvas(gpu::Api api);

    // Whether the element that holds the canvas and the overlay of the page is fullscreen. SDL follows only a fullscreen of the canvas itself, so the page reports it.
    [[nodiscard]] static bool isFullscreen() noexcept;

    // The pixels of the screen under the box of the canvas and those in each CSS pixel, which has no area while the page hides the canvas.
    [[nodiscard]] static CanvasPixels::Count getCanvasPixels();

    // Sizes the drawing buffer of the canvas to the window and tells the page the width of the drawable, which turns framebuffer pixels into page pixels over the canvas.
    static void resizeCanvas(const gpu::Surface::Size& size);

    // Returns how many nanoseconds ago the browser began the refresh that the frame of the engine belongs to, which each frame asks once, on the page as in its worker.
    [[nodiscard]] static std::uint64_t takeFrameAge() noexcept;

    // Leaves the refreshes of the page out while a session of WebXR plays the frames at the pace of its headset.
    static void holdFrameTimes(bool held) noexcept;

    // The sentence that refuses a mode of the mouse that a browser cannot keep, which are the modes that keep the pointer inside the page.
    [[nodiscard]] static std::optional<std::string> refuseMouseMode(Window::MouseMode value);

    // Tells the page to fade its splash out over the seconds, once the app drew its first complete frame.
    static void endSplashScreen(float fadeOutSeconds);

    // The text of the last paste into the page or the last text it wrote, which a paste of the person into a field of the UI reads.
    [[nodiscard]] static std::string getClipboard();

    // A hidden page sends the app to the background and a visible one brings it back. A page that goes away also makes the user data of the app durable.
    static void setVisible(bool visible);
    static void hide();

    // Puts the element that holds the canvas and the overlay of the page in fullscreen on the screen with the id, or takes the page out of it, and answers once the browser settled it. A newer change replaces one that the browser has not settled, which answers `Denied`, and starts once the browser settled it.
    void setFullscreen(bool value, std::string_view display, std::function<void(SystemAnswer answer)> callback);

    // Keeps the screen on through a wake lock of the browser while the page shows, or lets it go, and answers with the first request of the lock.
    void setScreenKeptOn(bool value, std::function<void(SystemAnswer answer)> callback);

    // Locks the pointer to the canvas, with the raw movement of the mouse that the option `unadjustedMovement` of the Pointer Lock API gives, or lets it go, and answers once the browser settled it. A browser without the option answers `Unsupported` for the raw movement, and keeps the lock before it.
    void lockPointer(bool value, bool raw, std::function<void(SystemAnswer answer)> callback);

    // Tells the runtime whether the pointer that the page locked reports the raw movement of the mouse.
    void setRawMouse(bool value) const;

    // The other calls that a browser may gate: the writes and reads of its clipboard, the request to see every screen and the lock of the orientation, which browsers allow only where the Screen Orientation API does, usually on a fullscreen page of a phone.
    void writeClipboard(std::string_view text, std::function<void(SystemAnswer answer)> callback);
    void readClipboard(std::function<void(SystemAnswer answer, std::string text)> callback);
    void requestEveryScreen(std::function<void(SystemAnswer answer)> callback);
    void lockOrientation(Orientation value, std::function<void(SystemAnswer answer)> callback);

    // Asks the browser for the sound that an interruption took, which answers `Granted` once the audio contexts of the page run again and `Denied` while a call or another app keeps it.
    void endAudioInterruption(std::function<void(SystemAnswer answer)> callback);

    // Downloads a file of the notices of the site, which answers `Granted` with its text and `Unsupported` with the sentence that says why it did not arrive.
    void readNotice(std::string_view file, std::function<void(SystemAnswer answer, std::string text)> callback);

    // Answers a gated call with the JSON `{state, message, missing, text}` of `SystemAnswer::fromJson` and the text of a read.
    void answerGatedCall(double id, const char* json);

  private:
    using GatedCallback = std::function<void(SystemAnswer answer, std::string text)>;

    // Keeps the callback of a gated call until the page answers it, and returns its id.
    [[nodiscard]] double awaitGatedCall(GatedCallback callback);
    [[nodiscard]] static GatedCallback withoutText(std::function<void(SystemAnswer answer)> callback);

    std::function<void(bool raw)> rawMouseListener;

    // The gated calls that the page has not answered yet.
    std::unordered_map<std::uint64_t, GatedCallback> gatedCalls;
    std::uint64_t nextGatedCall = 1;
};

} // namespace haylen::platform::web
