#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/platform/CrashReportsProvider.hpp"
#include "platform/RuntimePlugin.hpp"

namespace haylen::platform {

// The provider of `haylen.platform.CrashReports` on the systems whose crashes `CrashGuard` catches, the fatal signals of POSIX and the unhandled exceptions of Windows.
class CrashReportsService final : public CrashReportsProvider {
  public:
    // Installs the handlers of `CrashGuard` and provides the reports through the runtime. The start of the process calls it before the services of the platform and the native parts of plugins load, so a crash reporter that a plugin installs finds the guard and hands each crash on to it.
    static void install(RuntimePlugin& runtime);

    void setReport(std::string_view path) override;
    [[nodiscard]] std::uint64_t getContextRoom() noexcept override;
    void setContext(std::string_view json) noexcept override;
};

} // namespace haylen::platform
