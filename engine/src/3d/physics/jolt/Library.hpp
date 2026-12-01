#pragma once

#include <cstddef>

namespace haylen::physics3d::jolt {

// Prepares Jolt once for the process. Its memory goes through the allocation functions of C++, so the allocations of the engine count it and a failure to allocate ends the app with its reason, and its types register for the shapes of the worlds. In the builds where Jolt checks its own rules, a check that fails is a bug of the engine, which `failCheck` reports.
class Library final {
  public:
    static void initialize();

    // Logs a check of Jolt that failed, with its expression, its message and its place, as an internal error of the engine, and ends the process, so a debugger, a crash reporter and a fuzzer see where it failed.
    [[noreturn]] static void failCheck(const char* expression, const char* message, const char* file, unsigned line) noexcept;

  private:
    [[nodiscard]] static bool setUp();
    static bool checkFailed(const char* expression, const char* message, const char* file, unsigned line);
    [[nodiscard]] static void* allocate(std::size_t size) noexcept;
    [[nodiscard]] static void* reallocate(void* block, std::size_t oldSize, std::size_t newSize) noexcept;
    static void release(void* block) noexcept;
    [[nodiscard]] static void* allocateAligned(std::size_t size, std::size_t alignment) noexcept;
    static void releaseAligned(void* block) noexcept;
};

} // namespace haylen::physics3d::jolt
