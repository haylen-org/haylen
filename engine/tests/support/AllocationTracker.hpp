#pragma once

#include <array>
#include <cstddef>
#include <string_view>

#if defined(__APPLE__)
#include <atomic>
#include <cstdint>
#include <mutex>

#include <mach-o/loader.h>
#elif defined(__ANDROID__)
#include <unwind.h>
#endif

namespace haylen::test {

// Watches the allocations of the current thread while it lives, which the test program sees through its own global allocation functions, so tests can show that an operation never allocates a whole file or package. Trackers nest, and only the innermost one counts.
class AllocationTracker final {
  public:
    AllocationTracker() noexcept;
    ~AllocationTracker();

    AllocationTracker(const AllocationTracker&) = delete;
    AllocationTracker& operator=(const AllocationTracker&) = delete;

    [[nodiscard]] std::size_t getLargest() const noexcept {
        return largest;
    }
    [[nodiscard]] std::size_t getTotal() const noexcept {
        return total;
    }
    [[nodiscard]] std::size_t getAllocations() const noexcept {
        return allocations;
    }

    // Called by the global allocation functions of the test program for every allocation, with the address of the code that asked for it.
    static void record(std::size_t size, const void* caller) noexcept;

    // Keeps a block that a test allocates only to measure its allocation, which an optimizer removes when nothing reads the block, as Clang does in a Release build.
    static void keep(const void* block) noexcept;
#if defined(__APPLE__)
    // How many times the tracker resolved the image that holds an address, which it does once for each image that dyld adds and never for an allocation.
    [[nodiscard]] static std::size_t getResolvedImages() noexcept {
        return resolvedImages.load(std::memory_order_relaxed);
    }
#endif

  private:
    // The bytes of the stack of an allocation that the web reads to see whether the WebGPU of the browser asked for it.
    static constexpr std::size_t kStackBytes = 65536;

    // Whether the code at the address belongs to the GPU driver of the system or to the validation layer of its graphics API, which allocate for every command buffer that a device records, beyond what the engine can change.
    [[nodiscard]] static bool isSystemGraphics(const void* caller) noexcept;
#if defined(__APPLE__)
    // The most images of the GPU driver and of the tools of Metal that a process loads in its life, where a Metal program with its validation loads two on a Mac.
    static constexpr std::size_t kGraphicsImages = 16;

    // The addresses of the code of one image, from its first byte to the byte past its last.
    struct CodeBounds {
        std::uintptr_t start = 0;
        std::uintptr_t end = 0;
    };

    // The code of one image of the GPU driver or of the tools of Metal, which other threads read without a lock while dyld adds and removes images. Each image that loads takes a slot of its own, which a reader sees only once the count of slots grows past it, and an image that unloads leaves its slot empty for good, so a reader only ever sees the bounds of that one image or an empty range.
    struct CodeRange {
        std::atomic<std::uintptr_t> start = 0;
        std::atomic<std::uintptr_t> end = 0;
    };

    // Finds the code of every image of graphics once, as dyld adds it, since resolving the image of every allocation with `dladdr` searches the symbols of that image each time, which costs far more than the allocation in the large test programs.
    static void watchImages() noexcept;
    static void addImage(const mach_header* header, intptr_t slide) noexcept;
    static void removeImage(const mach_header* header, intptr_t slide) noexcept;
    [[nodiscard]] static CodeBounds getCode(const mach_header* header, intptr_t slide) noexcept;
    [[nodiscard]] static const char* resolveImage(const void* address) noexcept;
    [[nodiscard]] static bool isGraphicsImage(std::string_view path) noexcept;

    static std::once_flag imagesWatched;
    // Keeps the changes of the slots one at a time, whatever thread dyld adds or removes an image on.
    static std::mutex imagesChanging;
    static std::atomic<std::size_t> resolvedImages;
    static std::array<CodeRange, kGraphicsImages> graphicsCode;
    static std::atomic<std::size_t> graphicsCount;
#endif
#if defined(__linux__)
    // The frames of the stack of an allocation that Linux reads to find the code that asked for it.
    static constexpr std::size_t kStackDepth = 24;

    [[nodiscard]] static bool isLinuxGraphics(const void* caller) noexcept;
    [[nodiscard]] static std::string_view getLibraryName(const void* address) noexcept;
    [[nodiscard]] static int captureStack(std::array<void*, kStackDepth>& frames) noexcept;
#endif
#if defined(__ANDROID__)
    // The frames that the unwinder of Android walked so far.
    struct StackWalk {
        std::array<void*, kStackDepth>* frames = nullptr;
        int depth = 0;
    };

    static _Unwind_Reason_Code addFrame(_Unwind_Context* context, void* walk) noexcept;
#endif

    static thread_local AllocationTracker* active;
    // The last block that a test kept, which the program writes as a side effect that no optimizer removes.
    static const void* volatile kept;

    AllocationTracker* previous;
    std::size_t largest = 0;
    std::size_t total = 0;
    std::size_t allocations = 0;
};

} // namespace haylen::test
