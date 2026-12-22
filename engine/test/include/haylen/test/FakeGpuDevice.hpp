// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `60a838def2b6350c5f82108f9fb1bbc995ffaf6b4170eb40d8f7d150815c3355`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/gpu/DeviceProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.gpu.Device`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGpuDevice final : public haylen::gpu::DeviceProvider {
  public:
    struct Answers {
        std::function<haylen::gpu::Api()> getApi;
        std::function<haylen::gpu::Language()> getLanguage;
        std::function<haylen::gpu::DeviceClient::Capabilities()> getCapabilities;
        std::function<haylen::gpu::CaptureTool()> getCaptureTool;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::gpu::Api getApi() noexcept override {
        calls.emplace_back("getApi");
        if (answers.getApi) {
            return answers.getApi();
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::Language getLanguage() noexcept override {
        calls.emplace_back("getLanguage");
        if (answers.getLanguage) {
            return answers.getLanguage();
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::DeviceClient::Capabilities getCapabilities() noexcept override {
        calls.emplace_back("getCapabilities");
        if (answers.getCapabilities) {
            return answers.getCapabilities();
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::CaptureTool getCaptureTool() override {
        calls.emplace_back("getCaptureTool");
        if (answers.getCaptureTool) {
            return answers.getCaptureTool();
        }
        return {};
    }
};

} // namespace haylen::test
