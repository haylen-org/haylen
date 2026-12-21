#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/platform/CrashReportsProvider.hpp"

namespace haylen::platform::headless {

// The reports of native crashes of the headless runtime, which keep the report file and the context that the engine hands them for the tests to read, since the headless runtime installs no handlers of crashes.
class CrashReports final : public CrashReportsProvider {
  public:
    void setReport(std::string_view path) override {
        report = path;
    }

    [[nodiscard]] std::uint64_t getContextRoom() noexcept override {
        return kContextRoom;
    }

    void setContext(std::string_view json) noexcept override {
        context = json;
    }

    [[nodiscard]] const std::string& getReport() const noexcept {
        return report;
    }

    [[nodiscard]] const std::string& getContext() const noexcept {
        return context;
    }

  private:
    static constexpr std::uint64_t kContextRoom = 32768;

    std::string report;
    std::string context;
};

} // namespace haylen::platform::headless
