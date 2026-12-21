#pragma once

#include <emscripten/html5_webgl.h>

#include <string>

namespace haylen::platform::web {

// The colors of the drawing buffer of the WebGL2 context of a canvas, which the browser shows as sRGB unless the page names another color space of the context, such as Display P3.
class GlColorSpace final {
  public:
    // Shows the colors of the drawing buffer as encoded colors of Display P3, and returns the sentence that says why the browser does not, which leaves them in sRGB, or an empty text where it does.
    [[nodiscard]] static std::string showDisplayP3(EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context);
};

} // namespace haylen::platform::web
