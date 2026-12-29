#include "gpu/opengl/GlxConfig.hpp"

#include <X11/Xlib.h>
#include <dlfcn.h>

#include <GL/glx.h>

#include <array>
#include <cstdint>
#include <memory>

namespace haylen::gpu::opengl {

// The functions of GLX come through the context, as every function of OpenGL does, and the one of Xlib from the library that the window of the context loaded, so the device links neither and a server without a window runs on a system without them.
void GlxConfig::complete(NativeHandles& handles, GlContext& context) noexcept {
    if (handles.windowing != Windowing::Glx || handles.display == 0 || handles.context == 0) {
        return;
    }

    const auto queryContext = reinterpret_cast<PFNGLXQUERYCONTEXTPROC>(context.getProcAddress("glXQueryContext"));
    const auto chooseConfig = reinterpret_cast<PFNGLXCHOOSEFBCONFIGPROC>(context.getProcAddress("glXChooseFBConfig"));
    const auto getAttribute = reinterpret_cast<PFNGLXGETFBCONFIGATTRIBPROC>(context.getProcAddress("glXGetFBConfigAttrib"));
    if (queryContext == nullptr || chooseConfig == nullptr || getAttribute == nullptr) {
        return;
    }

    void* library = dlopen("libX11.so.6", RTLD_NOW | RTLD_NOLOAD);
    if (library == nullptr) {
        return;
    }

    // The library stays loaded while the context lives, so the handle that this lookup took goes back at once.
    const auto release = reinterpret_cast<decltype(&XFree)>(dlsym(library, "XFree"));
    dlclose(library);
    if (release == nullptr) {
        return;
    }

    auto* display = reinterpret_cast<Display*>(static_cast<std::uintptr_t>(handles.display));
    auto* glxContext = reinterpret_cast<GLXContext>(static_cast<std::uintptr_t>(handles.context));
    int id = 0;
    if (queryContext(display, glxContext, GLX_FBCONFIG_ID, &id) != Success) {
        return;
    }

    const std::array<int, 3> attributes{GLX_FBCONFIG_ID, id, None};
    int count = 0;
    const std::unique_ptr<GLXFBConfig, decltype(&XFree)> configs(chooseConfig(display, DefaultScreen(display), attributes.data(), &count), release);
    if (configs == nullptr || count < 1) {
        return;
    }

    int visual = 0;
    if (getAttribute(display, configs.get()[0], GLX_VISUAL_ID, &visual) != Success) {
        return;
    }

    handles.config = reinterpret_cast<std::uintptr_t>(configs.get()[0]);
    handles.visual = static_cast<std::uint64_t>(visual);
}

} // namespace haylen::gpu::opengl
