#include "runtime/web/GlColorSpace.hpp"

#include <emscripten/em_macros.h>
#include <emscripten/emscripten.h>

// clang-format off
EM_JS_DEPS(haylen_web_gl_color_space, "$GL");

// A browser that knows no color space of drawing buffers ignores the property, and one that knows it keeps only a color space that it takes, so the context tells which one it shows.
EM_JS(int, haylen_js_show_display_p3, (EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context), {
    const gl = GL.getContext(context).GLctx;
    if (!("drawingBufferColorSpace" in gl)) {
        return 0;
    }

    gl.drawingBufferColorSpace = "display-p3";
    return gl.drawingBufferColorSpace === "display-p3" ? 1 : 0;
});
// clang-format on

namespace haylen::platform::web {

std::string GlColorSpace::showDisplayP3(EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context) {
    if (haylen_js_show_display_p3(context) == 1) {
        return {};
    }

    return "This browser shows the WebGL2 canvas in the colors of sRGB, since it takes no drawing buffer of Display P3.";
}

} // namespace haylen::platform::web
