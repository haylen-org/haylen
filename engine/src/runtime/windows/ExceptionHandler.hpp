#pragma once

#include <filesystem>
#include <span>
#include <string_view>

struct _EXCEPTION_POINTERS;

namespace haylen::platform::windows {

// The unhandled exceptions of Windows, which reach `CrashGuard::reportCrash` and then the filter that was there before, or the system without one. Every thread of the process keeps room on its stack for the filter, so a stack overflow of any of them is reported too.
class ExceptionHandler final {
  public:
    static void install();
    static void writeFile(const std::filesystem::path::value_type* file, std::span<const std::string_view> pieces) noexcept;

  private:
    // The bytes of the stack that an overflow leaves to the filter, which writes the report with the calls of the C library.
    static constexpr unsigned long kFilterStackSize = 64 * 1024;

    // Windows takes the room for the calling thread alone, and the C++ runtime initializes this variable as each thread starts, so the threads of the libraries keep their room too.
    static const thread_local bool roomKept;
    [[nodiscard]] static bool keepRoom() noexcept;

    using ExceptionFilter = long(__stdcall*)(_EXCEPTION_POINTERS* info);

    static long __stdcall handleException(_EXCEPTION_POINTERS* info);
    [[nodiscard]] static std::string_view describeException(unsigned long code) noexcept;

    // The filter lives as long as the process, since an exception may reach it while the process ends.
    static ExceptionFilter& previousFilter;
};

} // namespace haylen::platform::windows
