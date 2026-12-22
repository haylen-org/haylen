#include "NativeDemoGpuFrames.hpp"

#include <dlfcn.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <string>

namespace native_demo {

// Linear DMA-BUFs in BGRA8 that GBM, the buffer manager of Mesa, makes on the render node of the GPU of the app and the processor fills, as a video decoder of Linux hands its frames over. The part loads GBM when the video starts, since a system without Mesa lacks it, and names its few functions and values by the stable interface of `gbm.h`.
struct NativeDemoGpuFrames::Native {
    static constexpr std::uint32_t kFormatArgb8888 = 0x34325241;
    static constexpr std::uint32_t kUseLinear = 1U << 4U;
    static constexpr std::uint32_t kTransferWrite = 1U << 1U;

    using CreateDevice = void* (*)(int descriptor);
    using DestroyDevice = void (*)(void* device);
    using CreateBuffer = void* (*)(void* device, std::uint32_t width, std::uint32_t height, std::uint32_t format, std::uint32_t flags);
    using DestroyBuffer = void (*)(void* buffer);
    using MapBuffer = void* (*)(void* buffer, std::uint32_t x, std::uint32_t y, std::uint32_t width, std::uint32_t height, std::uint32_t flags, std::uint32_t* stride, void** mapping);
    using UnmapBuffer = void (*)(void* buffer, void* mapping);
    using ExportBuffer = int (*)(void* buffer);
    using ReadStride = std::uint32_t (*)(void* buffer);
    using ReadOffset = std::uint32_t (*)(void* buffer, int plane);
    using ReadModifier = std::uint64_t (*)(void* buffer);

    struct Buffer {
        void* buffer = nullptr;
        int descriptor = -1;
        std::uint32_t stride = 0;
        std::uint32_t offset = 0;
        std::uint64_t modifier = 0;
    };

    Native() = default;
    Native(const Native&) = delete;
    Native& operator=(const Native&) = delete;

    ~Native() {
        for (const Buffer& buffer : buffers) {
            if (buffer.descriptor >= 0) {
                close(buffer.descriptor);
            }

            if (buffer.buffer != nullptr) {
                destroyBuffer(buffer.buffer);
            }
        }

        if (device != nullptr) {
            destroyDevice(device);
        }

        if (node >= 0) {
            close(node);
        }

        if (library != nullptr) {
            dlclose(library);
        }
    }

    void* library = nullptr;
    int node = -1;
    void* device = nullptr;
    CreateDevice createDevice = nullptr;
    DestroyDevice destroyDevice = nullptr;
    CreateBuffer createBuffer = nullptr;
    DestroyBuffer destroyBuffer = nullptr;
    MapBuffer mapBuffer = nullptr;
    UnmapBuffer unmapBuffer = nullptr;
    ExportBuffer exportBuffer = nullptr;
    ReadStride readStride = nullptr;
    ReadOffset readOffset = nullptr;
    ReadModifier readModifier = nullptr;
    std::array<Buffer, kBuffers> buffers{};
    std::uint32_t width = 0;
    std::uint32_t height = 0;

    template <typename Function> void find(Function& function, const char* name) {
        function = reinterpret_cast<Function>(dlsym(library, name));
        if (function == nullptr) {
            throw std::runtime_error(std::string("The GBM of this system lacks \"") + name + "\".");
        }
    }

    // The render node of the GPU, the file of `/dev/dri` whose device numbers the adapter holds.
    [[nodiscard]] static std::filesystem::path findNode(std::uint64_t adapter) {
        const auto nodeMajor = static_cast<unsigned>(adapter >> 32U);
        const auto nodeMinor = static_cast<unsigned>(adapter & 0xFFFFFFFFU);
        std::error_code failure;
        for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator("/dev/dri", failure)) {
            struct stat status{};
            if (stat(entry.path().c_str(), &status) == 0 && S_ISCHR(status.st_mode) && major(status.st_rdev) == nodeMajor && minor(status.st_rdev) == nodeMinor) {
                return entry.path();
            }
        }

        throw std::runtime_error("This system has no render node of the GPU of the app in \"/dev/dri\".");
    }
};

std::uint32_t NativeDemoGpuFrames::getKind() const noexcept {
    return HAYLEN_PLATFORM_VIDEO_STREAM_BUFFER_KIND_DMA_BUF;
}

std::shared_ptr<NativeDemoGpuFrames::Native> NativeDemoGpuFrames::open(std::uint64_t adapter, std::uint32_t width, std::uint32_t height) {
    if (adapter == 0) {
        throw std::runtime_error("The graphics device of the app names no render node of its GPU.");
    }

    auto made = std::make_shared<Native>();
    made->width = width;
    made->height = height;
    made->library = dlopen("libgbm.so.1", RTLD_NOW | RTLD_LOCAL);
    if (made->library == nullptr) {
        throw std::runtime_error("This system has no GBM, which Mesa installs.");
    }

    made->find(made->createDevice, "gbm_create_device");
    made->find(made->destroyDevice, "gbm_device_destroy");
    made->find(made->createBuffer, "gbm_bo_create");
    made->find(made->destroyBuffer, "gbm_bo_destroy");
    made->find(made->mapBuffer, "gbm_bo_map");
    made->find(made->unmapBuffer, "gbm_bo_unmap");
    made->find(made->exportBuffer, "gbm_bo_get_fd");
    made->find(made->readStride, "gbm_bo_get_stride");
    made->find(made->readOffset, "gbm_bo_get_offset");
    made->find(made->readModifier, "gbm_bo_get_modifier");

    made->node = ::open(Native::findNode(adapter).c_str(), O_RDWR | O_CLOEXEC);
    made->device = made->node >= 0 ? made->createDevice(made->node) : nullptr;
    if (made->device == nullptr) {
        throw std::runtime_error("GBM opened no device on the render node of the GPU of the app.");
    }

    for (Native::Buffer& buffer : made->buffers) {
        buffer.buffer = made->createBuffer(made->device, width, height, Native::kFormatArgb8888, Native::kUseLinear);
        if (buffer.buffer == nullptr) {
            throw std::runtime_error("GBM made no linear buffer for the video.");
        }

        buffer.descriptor = made->exportBuffer(buffer.buffer);
        if (buffer.descriptor < 0) {
            throw std::runtime_error("GBM exported no DMA-BUF of a buffer of the video.");
        }

        buffer.stride = made->readStride(buffer.buffer);
        buffer.offset = made->readOffset(buffer.buffer, 0);
        buffer.modifier = made->readModifier(buffer.buffer);
    }

    return made;
}

// The processor writes the rows into the mapped buffer, whose writes are done once it unmaps, so the frame needs no fence.
void NativeDemoGpuFrames::fill(Native& native, std::size_t index, std::span<const std::uint8_t> pixels, HaylenPlatformVideoStreamGpuFrame& frame) {
    const Native::Buffer& buffer = native.buffers[index];
    std::uint32_t stride = 0;
    void* mapping = nullptr;
    auto* mapped = static_cast<std::uint8_t*>(native.mapBuffer(buffer.buffer, 0, 0, native.width, native.height, Native::kTransferWrite, &stride, &mapping));
    if (mapped == nullptr) {
        throw std::runtime_error("GBM mapped no buffer of the video.");
    }

    const std::size_t row = std::size_t{native.width} * 4;
    for (std::uint32_t line = 0; line < native.height; ++line) {
        std::memcpy(mapped + (std::size_t{line} * stride), pixels.data() + (std::size_t{line} * row), row);
    }

    native.unmapBuffer(buffer.buffer, mapping);
    frame.handle = static_cast<std::uint64_t>(buffer.descriptor);
    frame.width = native.width;
    frame.height = native.height;
    frame.stride = buffer.stride;
    frame.offset = buffer.offset;
    frame.modifier = buffer.modifier;
}

} // namespace native_demo
