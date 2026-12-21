#pragma once

#include <emscripten/html5_webgl.h>

namespace haylen::platform::web {

// How the WebGL2 context of a canvas lives through a loss. A browser keeps one context for each canvas and answers that context, still lost, to every later request, and it restores the context only when the page prevented the default of the event `webglcontextlost`. So the page keeps the context of its canvas, and the device that replaces a lost one draws through it once the browser restored it, with its extensions enabled again, since a restored context forgets them.
class GlContextLoss final {
  public:
    // Lets the browser restore the context of the canvas after a loss, through the engine side of the web runtime, which runs where the canvas is, on the page or in the dedicated worker of the Worker mode.
    static void watch(EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context);

    // Whether the browser holds the context lost, which it is from the loss until the browser restored it.
    [[nodiscard]] static bool isLost(EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context);

    // How many times the browser lost the context of the canvas, counted as each loss reaches the page, also a loss that the browser already restored.
    [[nodiscard]] static int getLossCount(EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context) noexcept;

    // Enables the extensions of a context that the browser restored again, as the context had them when it was made.
    static void restore(EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context);
};

} // namespace haylen::platform::web
