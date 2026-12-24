// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `f65977001f1f671c43de837e8180e782741a581b38ab5f68b921f9b86aa5a690`.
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
        std::function<haylen::gpu::DeviceCapabilities()> getCapabilities;
        std::function<haylen::gpu::CaptureTool()> getCaptureTool;
        std::function<haylen::gpu::GraphicsDeviceClient()> getGraphicsDevice;
        std::function<haylen::gpu::GraphicsQueueClient()> getPreparationQueue;
        std::function<haylen::gpu::GraphicsQueueClient()> getPipelineQueue;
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

    [[nodiscard]] haylen::gpu::DeviceCapabilities getCapabilities() noexcept override {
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

    [[nodiscard]] haylen::gpu::GraphicsDeviceClient getGraphicsDevice() override {
        calls.emplace_back("getGraphicsDevice");
        if (answers.getGraphicsDevice) {
            return answers.getGraphicsDevice();
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::GraphicsQueueClient getPreparationQueue() override {
        calls.emplace_back("getPreparationQueue");
        if (answers.getPreparationQueue) {
            return answers.getPreparationQueue();
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::GraphicsQueueClient getPipelineQueue() override {
        calls.emplace_back("getPipelineQueue");
        if (answers.getPipelineQueue) {
            return answers.getPipelineQueue();
        }
        return {};
    }
};

} // namespace haylen::test
