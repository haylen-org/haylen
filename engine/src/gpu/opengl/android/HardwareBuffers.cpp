#include "gpu/opengl/HardwareBuffers.hpp"

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#include <android/hardware_buffer.h>
#include <unistd.h>

#include <array>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "gpu/android/FrameBuffers.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::gpu::opengl {

// The context of the device with the functions of the extensions of EGL and OpenGL ES that hand a buffer of Android to a renderbuffer and its fences to the compositor, which the display of the context offers or not.
struct HardwareBuffers::Functions {
    static constexpr std::array<std::string_view, 5> kExtensions{"EGL_ANDROID_get_native_client_buffer", "EGL_ANDROID_image_native_buffer", "EGL_KHR_image_base", "EGL_ANDROID_native_fence_sync", "EGL_KHR_wait_sync"};

    Context& context;
    EGLDisplay display = EGL_NO_DISPLAY;
    PFNEGLGETNATIVECLIENTBUFFERANDROIDPROC getNativeClientBuffer = nullptr;
    PFNEGLCREATEIMAGEKHRPROC createImage = nullptr;
    PFNEGLDESTROYIMAGEKHRPROC destroyImage = nullptr;
    PFNEGLCREATESYNCKHRPROC createSync = nullptr;
    PFNEGLDESTROYSYNCKHRPROC destroySync = nullptr;
    PFNEGLWAITSYNCKHRPROC waitSync = nullptr;
    PFNEGLDUPNATIVEFENCEFDANDROIDPROC dupNativeFence = nullptr;
    PFNGLEGLIMAGETARGETRENDERBUFFERSTORAGEOESPROC imageTargetRenderbuffer = nullptr;
    PFNGLEGLIMAGETARGETTEXTURE2DOESPROC imageTargetTexture = nullptr;

    // The functions of the display of the current context, or none when the display or the context lacks one of the extensions.
    [[nodiscard]] static std::unique_ptr<Functions> load(Context& owner) {
        const EGLDisplay display = eglGetCurrentDisplay();
        if (display == EGL_NO_DISPLAY || !owner.gl.getFeatures().eglImage) {
            return nullptr;
        }

        const char* listed = eglQueryString(display, EGL_EXTENSIONS);
        if (listed == nullptr) {
            return nullptr;
        }

        const std::string extensions = std::format(" {} ", listed);
        for (const std::string_view extension : kExtensions) {
            if (extensions.find(std::format(" {} ", extension)) == std::string::npos) {
                return nullptr;
            }
        }

        auto loaded = std::make_unique<Functions>(Functions{.context = owner, .display = display});
        loaded->getNativeClientBuffer = reinterpret_cast<PFNEGLGETNATIVECLIENTBUFFERANDROIDPROC>(eglGetProcAddress("eglGetNativeClientBufferANDROID"));
        loaded->createImage = reinterpret_cast<PFNEGLCREATEIMAGEKHRPROC>(eglGetProcAddress("eglCreateImageKHR"));
        loaded->destroyImage = reinterpret_cast<PFNEGLDESTROYIMAGEKHRPROC>(eglGetProcAddress("eglDestroyImageKHR"));
        loaded->createSync = reinterpret_cast<PFNEGLCREATESYNCKHRPROC>(eglGetProcAddress("eglCreateSyncKHR"));
        loaded->destroySync = reinterpret_cast<PFNEGLDESTROYSYNCKHRPROC>(eglGetProcAddress("eglDestroySyncKHR"));
        loaded->waitSync = reinterpret_cast<PFNEGLWAITSYNCKHRPROC>(eglGetProcAddress("eglWaitSyncKHR"));
        loaded->dupNativeFence = reinterpret_cast<PFNEGLDUPNATIVEFENCEFDANDROIDPROC>(eglGetProcAddress("eglDupNativeFenceFDANDROID"));
        loaded->imageTargetRenderbuffer = reinterpret_cast<PFNGLEGLIMAGETARGETRENDERBUFFERSTORAGEOESPROC>(eglGetProcAddress("glEGLImageTargetRenderbufferStorageOES"));
        loaded->imageTargetTexture = reinterpret_cast<PFNGLEGLIMAGETARGETTEXTURE2DOESPROC>(eglGetProcAddress("glEGLImageTargetTexture2DOES"));

        const bool complete = loaded->getNativeClientBuffer != nullptr && loaded->createImage != nullptr && loaded->destroyImage != nullptr && loaded->createSync != nullptr && loaded->destroySync != nullptr && loaded->waitSync != nullptr && loaded->dupNativeFence != nullptr && loaded->imageTargetRenderbuffer != nullptr && loaded->imageTargetTexture != nullptr;
        return complete ? std::move(loaded) : nullptr;
    }
};

HardwareBuffers::HardwareBuffers(Context& owner) : functions(Functions::load(owner)) {}

HardwareBuffers::~HardwareBuffers() = default;

bool HardwareBuffers::isSupported() const noexcept {
    return functions != nullptr;
}

// The buffer holds the 8-bit colors of the window of the app, whose configuration of EGL takes 8 bits for each color.
HardwareBuffers::Buffer HardwareBuffers::make(int width, int height) {
    const AHardwareBuffer_Desc description{.width = static_cast<std::uint32_t>(width), .height = static_cast<std::uint32_t>(height), .layers = 1, .format = AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM, .usage = AHARDWAREBUFFER_USAGE_GPU_COLOR_OUTPUT | AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE | AHARDWAREBUFFER_USAGE_COMPOSER_OVERLAY, .stride = 0, .rfu0 = 0, .rfu1 = 0};
    AHardwareBuffer* buffer = nullptr;
    if (AHardwareBuffer_allocate(&description, &buffer) != 0) {
        throw std::runtime_error(std::format("Android refused a buffer of {} by {} pixels for the frames that move native views with the window.", width, height));
    }

    Buffer made{.buffer = buffer};
    const EGLint attributes = EGL_NONE;
    const EGLClientBuffer client = functions->getNativeClientBuffer(buffer);
    const EGLImageKHR image = functions->createImage(functions->display, EGL_NO_CONTEXT, EGL_NATIVE_BUFFER_ANDROID, client, &attributes);
    if (image == EGL_NO_IMAGE_KHR) {
        destroy(made);
        throw std::runtime_error(std::format("The driver of OpenGL ES refused a buffer of {} by {} pixels for the frames that move native views with the window.", width, height));
    }

    made.image = image;
    Gl& gl = functions->context.gl;
    gl.genRenderbuffers(1, &made.renderbuffer);
    gl.bindRenderbuffer(Gl::kRenderbuffer, made.renderbuffer);
    functions->imageTargetRenderbuffer(Gl::kRenderbuffer, image);
    gl.bindRenderbuffer(Gl::kRenderbuffer, 0);
    return made;
}

void HardwareBuffers::destroy(const Buffer& buffer) noexcept {
    Context& context = functions->context;
    if (buffer.renderbuffer != 0 && !context.isLost()) {
        context.gl.deleteRenderbuffers(1, &buffer.renderbuffer);
    }

    if (buffer.image != nullptr) {
        functions->destroyImage(functions->display, buffer.image);
    }

    AHardwareBuffer_release(static_cast<AHardwareBuffer*>(buffer.buffer));
}

// The driver gives the fence of a sync only once its commands left for the GPU, so the commands are flushed first.
int HardwareBuffers::makeFence() {
    const EGLint attributes = EGL_NONE;
    const EGLSyncKHR sync = functions->createSync(functions->display, EGL_SYNC_NATIVE_FENCE_ANDROID, &attributes);
    if (sync == EGL_NO_SYNC_KHR) {
        throw std::runtime_error("The driver of OpenGL ES gave no fence for a frame that moves native views with the window.");
    }

    functions->context.gl.flush();
    const int fence = functions->dupNativeFence(functions->display, sync);
    functions->destroySync(functions->display, sync);
    if (fence == EGL_NO_NATIVE_FENCE_FD_ANDROID) {
        throw std::runtime_error("The driver of OpenGL ES gave no fence for a frame that moves native views with the window.");
    }

    return fence;
}

// A sync of the fence takes its file descriptor once it exists, so the fence is closed here only when the driver refuses it.
void HardwareBuffers::waitFence(int fence) {
    const std::array<EGLint, 3> attributes{EGL_SYNC_NATIVE_FENCE_FD_ANDROID, fence, EGL_NONE};
    const EGLSyncKHR sync = functions->createSync(functions->display, EGL_SYNC_NATIVE_FENCE_ANDROID, attributes.data());
    if (sync == EGL_NO_SYNC_KHR) {
        closeFence(fence);
        throw std::runtime_error("The driver of OpenGL ES refused to wait for the fence of a buffer of the platform.");
    }

    const EGLint waited = functions->waitSync(functions->display, sync, 0);
    functions->destroySync(functions->display, sync);
    if (waited != EGL_TRUE) {
        throw std::runtime_error("The driver of OpenGL ES refused to wait for the fence of a buffer of the platform.");
    }
}

// The buffer of a producer, such as a frame that a plugin drew or a frame of the camera, is read as it is, so its size and its format must be those of the frame, and its image keeps the pixels that the producer wrote.
std::optional<void*> HardwareBuffers::importFrame(std::uint64_t handle, int width, int height, FrameFormat format, int fence) {
    auto* buffer = reinterpret_cast<AHardwareBuffer*>(static_cast<std::uintptr_t>(handle));
    FrameBuffers::check(buffer, width, height, format);

    const std::array<EGLint, 3> attributes{EGL_IMAGE_PRESERVED_KHR, EGL_TRUE, EGL_NONE};
    const EGLImageKHR image = functions->createImage(functions->display, EGL_NO_CONTEXT, EGL_NATIVE_BUFFER_ANDROID, functions->getNativeClientBuffer(buffer), attributes.data());
    if (image == EGL_NO_IMAGE_KHR) {
        throw std::runtime_error("The driver of OpenGL ES refused the hardware buffer of a video frame, so it cannot show the frame without a copy. Push the pixels of the frame instead.");
    }

    if (fence < 0) {
        return image;
    }

    // The producer keeps its fence open until the device lets go of the frame, so the GPU waits for a copy.
    const int copy = dup(fence);
    if (copy < 0) {
        functions->destroyImage(functions->display, image);
        throw std::runtime_error("Android refused a copy of the fence of a video frame.");
    }

    try {
        waitFence(copy);
    } catch (...) {
        functions->destroyImage(functions->display, image);
        throw;
    }

    return image;
}

// OpenGL keeps the errors of earlier calls until something reads them, so those reach the log first and the error that is left tells whether the driver took the image.
void HardwareBuffers::bindFrame(Gl::Enum target, void* image) {
    Gl& gl = functions->context.gl;
    for (Gl::Enum error = gl.getError(); error != Gl::kNoError; error = gl.getError()) {
        core::Log::error("OpenGL reported the error 0x{:04X} before the import of a video frame.", error);
    }

    functions->imageTargetTexture(target, image);
    if (gl.getError() != Gl::kNoError) {
        throw std::runtime_error("The driver of OpenGL ES does not sample the hardware buffer of a video frame, so it cannot show the frame without a copy. Push the pixels of the frame instead.");
    }
}

void HardwareBuffers::destroyFrame(void* image) noexcept {
    functions->destroyImage(functions->display, image);
}

void HardwareBuffers::closeFence(int fence) noexcept {
    if (fence >= 0) {
        close(fence);
    }
}

} // namespace haylen::gpu::opengl
