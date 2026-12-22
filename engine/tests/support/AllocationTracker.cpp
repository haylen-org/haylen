#include "support/AllocationTracker.hpp"

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <new>
#include <string_view>

#if defined(__APPLE__)
#include <cstdio>
#include <cstring>

#include <dlfcn.h>
#include <mach-o/dyld.h>
#elif defined(__EMSCRIPTEN__)
#include <emscripten.h>

#include <array>
#elif defined(__ANDROID__)
#include <dlfcn.h>
#elif defined(__linux__)
#include <dlfcn.h>
#include <execinfo.h>
#elif defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
#endif

#if defined(__EMSCRIPTEN__)
// The stack of an error names its last 10 frames in V8, which the frames of the C++ library fill before the function of the port of WebGPU that allocates through it, such as the event that the port keeps for a callback of the queue, so the tracker reads deeper stacks.
// clang-format off
EM_JS(void, haylen_js_deepen_stacks, (), {
    Error.stackTraceLimit = 64;
});
// clang-format on
#endif

namespace haylen::test {

thread_local AllocationTracker* AllocationTracker::active = nullptr;
const void* volatile AllocationTracker::kept = nullptr;
#if defined(__APPLE__)
std::once_flag AllocationTracker::imagesWatched;
std::mutex AllocationTracker::imagesChanging;
std::atomic<std::size_t> AllocationTracker::resolvedImages = 0;
std::array<AllocationTracker::CodeRange, AllocationTracker::kGraphicsImages> AllocationTracker::graphicsCode;
std::atomic<std::size_t> AllocationTracker::graphicsCount = 0;
#endif

AllocationTracker::AllocationTracker() noexcept : previous(active) {
#if defined(__EMSCRIPTEN__)
    haylen_js_deepen_stacks();
#elif defined(__APPLE__)
    std::call_once(imagesWatched, &AllocationTracker::watchImages);
#endif
    active = this;
}

AllocationTracker::~AllocationTracker() {
    active = previous;
}

void AllocationTracker::record(std::size_t size, const void* caller) noexcept {
#if defined(_MSC_VER) && _ITERATOR_DEBUG_LEVEL != 0
    // The checked iterators of the debug library of MSVC give every container a proxy that the library allocates on its own, so the tracker leaves out the allocations of the size of that proxy there, while the other libraries count every size.
    if (size == sizeof(std::_Container_proxy)) {
        return;
    }
#endif
    if (active == nullptr || isSystemGraphics(caller)) {
        return;
    }

    active->largest = std::max(active->largest, size);
    active->total += size;
    ++active->allocations;
}

void AllocationTracker::keep(const void* block) noexcept {
    kept = block;
}

// The GPU drivers of Apple platforms live in the extensions of the system, the simulators draw through the private frameworks of their Metal driver, and Metal validates through the private framework of its tools. On the web the WebGPU of the browser comes through its port, which makes a handle in the memory of the program for every command encoder, pass and command buffer, and the stack of an allocation names the functions of that port, which start with "wgpu" or "emwgpu". On Linux the Vulkan loader, its layers and the drivers, with the compiler that software drivers build their shaders with, are libraries of the system that allocate through the allocation functions of the program, and so are the libraries of EGL, OpenGL ES and Vulkan of Android, which the emulator and the vendors of GPUs bring.
#if defined(__EMSCRIPTEN__)
bool AllocationTracker::isSystemGraphics(const void*) noexcept {
    // The stack is too long for the stack of the program, and the web runs the tests on one thread.
    static std::array<char, kStackBytes> stack{};
    emscripten_get_callstack(EM_LOG_JS_STACK, stack.data(), static_cast<int>(stack.size()));
    const std::string_view frames(stack.data());
    for (std::size_t found = frames.find("wgpu"); found != std::string_view::npos; found = frames.find("wgpu", found + 1)) {
        const std::size_t next = found + 4;
        if (next < frames.size() && frames[next] >= 'A' && frames[next] <= 'Z') {
            return true;
        }
    }

    return false;
}
#elif defined(__APPLE__)
bool AllocationTracker::isSystemGraphics(const void* caller) noexcept {
    const auto address = reinterpret_cast<std::uintptr_t>(caller);
    const std::size_t count = graphicsCount.load(std::memory_order_acquire);
    for (std::size_t slot = 0; slot < count; ++slot) {
        const CodeRange& code = graphicsCode[slot];
        if (address >= code.start.load(std::memory_order_acquire) && address < code.end.load(std::memory_order_acquire)) {
            return true;
        }
    }

    return false;
}
#elif defined(__linux__)
bool AllocationTracker::isSystemGraphics(const void* caller) noexcept {
    return isLinuxGraphics(caller);
}
#else
bool AllocationTracker::isSystemGraphics(const void*) noexcept {
    return false;
}
#endif

#if defined(__APPLE__)
// Dyld calls the function of added images at once for every image that the process holds, and then for every image that it loads, one call at a time.
void AllocationTracker::watchImages() noexcept {
    _dyld_register_func_for_add_image(&AllocationTracker::addImage);
    _dyld_register_func_for_remove_image(&AllocationTracker::removeImage);
}

void AllocationTracker::addImage(const mach_header* header, intptr_t slide) noexcept {
    const char* path = resolveImage(header);
    if (path == nullptr || !isGraphicsImage(path)) {
        return;
    }

    const CodeBounds bounds = getCode(header, slide);
    const std::lock_guard lock(imagesChanging);
    const std::size_t slot = graphicsCount.load(std::memory_order_relaxed);
    if (slot == kGraphicsImages) {
        std::fprintf(stderr, "The allocation tracker holds the code of at most %zu images of the GPU driver and of the tools of Metal, and the image \"%s\" is one more. Raise \"kGraphicsImages\" of the tracker.\n", kGraphicsImages, path);
        std::abort();
    }

    graphicsCode[slot].start.store(bounds.start, std::memory_order_relaxed);
    graphicsCode[slot].end.store(bounds.end, std::memory_order_relaxed);
    graphicsCount.store(slot + 1, std::memory_order_release);
}

void AllocationTracker::removeImage(const mach_header* header, intptr_t slide) noexcept {
    const CodeBounds bounds = getCode(header, slide);
    if (bounds.start == 0) {
        return;
    }

    const std::lock_guard lock(imagesChanging);
    const std::size_t count = graphicsCount.load(std::memory_order_relaxed);
    for (std::size_t slot = 0; slot < count; ++slot) {
        CodeRange& code = graphicsCode[slot];
        if (code.start.load(std::memory_order_relaxed) == bounds.start) {
            code.end.store(0, std::memory_order_relaxed);
            code.start.store(0, std::memory_order_relaxed);
        }
    }
}

// Every resolution searches the symbols of the image, so the tracker counts them to show that an allocation never pays for one.
const char* AllocationTracker::resolveImage(const void* address) noexcept {
    resolvedImages.fetch_add(1, std::memory_order_relaxed);
    Dl_info image{};
    if (dladdr(address, &image) == 0) {
        return nullptr;
    }

    return image.dli_fname;
}

// The code of an image lies in its segment "__TEXT", which starts with the header of the image.
AllocationTracker::CodeBounds AllocationTracker::getCode(const mach_header* header, intptr_t slide) noexcept {
    if (header->magic != MH_MAGIC_64) {
        return {};
    }

    const auto* command = reinterpret_cast<const load_command*>(reinterpret_cast<const mach_header_64*>(header) + 1);
    for (std::uint32_t index = 0; index < header->ncmds; ++index) {
        if (command->cmd == LC_SEGMENT_64) {
            const auto* segment = reinterpret_cast<const segment_command_64*>(command);
            if (std::strncmp(segment->segname, SEG_TEXT, sizeof(segment->segname)) == 0) {
                const std::uintptr_t start = static_cast<std::uintptr_t>(segment->vmaddr) + static_cast<std::uintptr_t>(slide);
                return {.start = start, .end = start + static_cast<std::uintptr_t>(segment->vmsize)};
            }
        }

        command = reinterpret_cast<const load_command*>(reinterpret_cast<const char*>(command) + command->cmdsize);
    }

    return {};
}

// The simulators load the system from the root of their runtime, so the folders of the system start inside that root there.
bool AllocationTracker::isGraphicsImage(std::string_view path) noexcept {
    const std::size_t system = path.find("/System/Library/");
    if (system == std::string_view::npos) {
        return false;
    }

    path.remove_prefix(system);
    return path.starts_with("/System/Library/Extensions/") || path.starts_with("/System/Library/PrivateFrameworks/MetalTools.framework/") || path.starts_with("/System/Library/PrivateFrameworks/MTLSim");
}
#endif

#if defined(__linux__)
// The libraries of Vulkan often allocate through the functions of the C++ library, which the program may hold itself, so the code that allocates is the first caller outside the program and the C++ library, while the allocations of the engine reach the start of their thread first.
bool AllocationTracker::isLinuxGraphics(const void* caller) noexcept {
    std::array<void*, kStackDepth> frames{};
    const int depth = captureStack(frames);
    const std::string_view program = getLibraryName(reinterpret_cast<const void*>(&AllocationTracker::record));
    const auto start = std::find(frames.begin(), frames.begin() + depth, caller);
    for (auto frame = start; frame != frames.begin() + depth; ++frame) {
        const std::string_view name = getLibraryName(*frame);
        if (name == program || name.starts_with("libstdc++") || name.starts_with("libc++")) {
            continue;
        }

        return name.starts_with("libvulkan") || name.starts_with("libVkLayer_") || name.starts_with("libnvidia-") || name.starts_with("libLLVM") || name.starts_with("libEGL") || name.starts_with("libGLES");
    }

    return false;
}

// Android has no `backtrace` before API level 33, so it walks the stack with the unwinder that every version has.
int AllocationTracker::captureStack(std::array<void*, kStackDepth>& frames) noexcept {
#if defined(__ANDROID__)
    StackWalk walk{.frames = &frames};
    _Unwind_Backtrace(&AllocationTracker::addFrame, &walk);
    return walk.depth;
#else
    return backtrace(frames.data(), static_cast<int>(frames.size()));
#endif
}

#if defined(__ANDROID__)
_Unwind_Reason_Code AllocationTracker::addFrame(_Unwind_Context* context, void* walk) noexcept {
    auto& state = *static_cast<StackWalk*>(walk);
    if (state.depth == static_cast<int>(state.frames->size())) {
        return _URC_END_OF_STACK;
    }

    (*state.frames)[static_cast<std::size_t>(state.depth++)] = reinterpret_cast<void*>(_Unwind_GetIP(context));
    return _URC_NO_REASON;
}
#endif

std::string_view AllocationTracker::getLibraryName(const void* address) noexcept {
    Dl_info image{};
    if (dladdr(address, &image) == 0 || image.dli_fname == nullptr) {
        return {};
    }

    const std::string_view path(image.dli_fname);
    return path.substr(path.find_last_of('/') + 1);
}
#endif

} // namespace haylen::test

// The standard names the replaceable allocation functions, so the program replaces them here, and they only forward to the tracker, with the address of the code that allocates, and to `malloc` and `free`. The array and nothrow forms are replaced too, since a sanitizer that replaces the forms a program leaves out would free its own allocations with the `free` of these, while the aligned forms keep their own pair.
void* operator new(std::size_t size) {
#if defined(_MSC_VER) && !defined(__clang__)
    haylen::test::AllocationTracker::record(size, _ReturnAddress());
#elif defined(__EMSCRIPTEN__)
    haylen::test::AllocationTracker::record(size, nullptr);
#else
    haylen::test::AllocationTracker::record(size, __builtin_return_address(0));
#endif
    if (void* memory = std::malloc(size == 0 ? 1 : size)) {
        return memory;
    }

    throw std::bad_alloc();
}

void* operator new[](std::size_t size) {
    return operator new(size);
}

void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
#if defined(_MSC_VER) && !defined(__clang__)
    haylen::test::AllocationTracker::record(size, _ReturnAddress());
#elif defined(__EMSCRIPTEN__)
    haylen::test::AllocationTracker::record(size, nullptr);
#else
    haylen::test::AllocationTracker::record(size, __builtin_return_address(0));
#endif
    return std::malloc(size == 0 ? 1 : size);
}

void* operator new[](std::size_t size, const std::nothrow_t& tag) noexcept {
    return operator new(size, tag);
}

void operator delete(void* memory) noexcept {
    std::free(memory);
}

void operator delete(void* memory, std::size_t) noexcept {
    std::free(memory);
}

void operator delete[](void* memory) noexcept {
    std::free(memory);
}

void operator delete[](void* memory, std::size_t) noexcept {
    std::free(memory);
}

void operator delete(void* memory, const std::nothrow_t&) noexcept {
    std::free(memory);
}

void operator delete[](void* memory, const std::nothrow_t&) noexcept {
    std::free(memory);
}
