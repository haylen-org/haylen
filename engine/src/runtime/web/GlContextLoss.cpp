#include "runtime/web/GlContextLoss.hpp"

#include <emscripten/em_macros.h>
#include <emscripten/emscripten.h>

// clang-format off
EM_JS_DEPS(haylen_web_gl_context_loss, "$GL");

EM_JS(void, haylen_js_watch_context_loss, (EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context), {
    Module.haylenRuntime.contextLoss.watch(GL.getContext(context).GLctx.canvas);
});

EM_JS(int, haylen_js_context_losses, (EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context), {
    return Module.haylenRuntime.contextLoss.count(GL.getContext(context).GLctx.canvas);
});

// Emscripten enables the extensions of a context once, when it registers the context, so a restored context enables them again through the same function.
EM_JS(void, haylen_js_restore_context, (EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context), {
    const restored = GL.getContext(context);
    restored.initExtensionsDone = false;
    GL.initExtensions(restored);
});
// clang-format on

namespace haylen::platform::web {

void GlContextLoss::watch(EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context) {
    haylen_js_watch_context_loss(context);
}

bool GlContextLoss::isLost(EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context) {
    return emscripten_is_webgl_context_lost(context) != 0;
}

int GlContextLoss::getLossCount(EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context) noexcept {
    return haylen_js_context_losses(context);
}

void GlContextLoss::restore(EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context) {
    haylen_js_restore_context(context);
}

} // namespace haylen::platform::web
