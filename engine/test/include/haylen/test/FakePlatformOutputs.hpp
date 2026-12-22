// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `1ff9d364c1b3a73a26aea28a77472b74bf5047bba02e4151d446f4d4c054ab37`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/OutputsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.Outputs`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformOutputs final : public haylen::platform::OutputsProvider {
  public:
    struct Answers {
        std::function<std::string_view(std::uint32_t number, std::string_view display, const haylen::platform::OutputsClient::Options& options)> open;
        std::function<void(std::uint32_t number)> close;
        std::function<haylen::platform::OutputsClient::Report(std::uint32_t number)> getReport;
        std::function<haylen::platform::GpuSurface(std::uint32_t number, const haylen::platform::GpuSurface& native)> prepareSurface;
        std::function<void(std::uint32_t number)> releaseSurface;
        std::function<void(bool value)> setExternalDisplays;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view open(std::uint32_t number, std::string_view display, const haylen::platform::OutputsClient::Options& options) override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open(number, display, options);
        }
        return {};
    }

    void close(std::uint32_t number) noexcept override {
        calls.emplace_back("close");
        if (answers.close) {
            answers.close(number);
        }
    }

    [[nodiscard]] haylen::platform::OutputsClient::Report getReport(std::uint32_t number) noexcept override {
        calls.emplace_back("getReport");
        if (answers.getReport) {
            return answers.getReport(number);
        }
        return {};
    }

    [[nodiscard]] haylen::platform::GpuSurface prepareSurface(std::uint32_t number, const haylen::platform::GpuSurface& native) override {
        calls.emplace_back("prepareSurface");
        if (answers.prepareSurface) {
            return answers.prepareSurface(number, native);
        }
        return {};
    }

    void releaseSurface(std::uint32_t number) noexcept override {
        calls.emplace_back("releaseSurface");
        if (answers.releaseSurface) {
            answers.releaseSurface(number);
        }
    }

    void setExternalDisplays(bool value) noexcept override {
        calls.emplace_back("setExternalDisplays");
        if (answers.setExternalDisplays) {
            answers.setExternalDisplays(value);
        }
    }
};

} // namespace haylen::test
