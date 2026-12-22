// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `8cedfe47122cf7eda672c89f1f6a4c0aefadfc983d5bf674f2aa94b74cf66739`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/gpu/DeviceRequesterProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.gpu.DeviceRequester`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGpuDeviceRequester final : public haylen::gpu::DeviceRequesterProvider {
  public:
    struct Answers {
        std::function<haylen::gpu::DeviceRequesterClient::Request(haylen::gpu::Api api, HaylenSink items)> request;
        std::function<void(haylen::gpu::Api api, haylen::gpu::DeviceRequesterClient::Outcome outcome, std::string_view reason)> answer;
        std::function<haylen::gpu::DeviceRequesterClient::Made(const haylen::gpu::DeviceRequesterClient::VulkanInstanceOptions& options)> createVulkanInstance;
        std::function<std::uint64_t(std::uint64_t instance)> getVulkanPhysicalDevice;
        std::function<haylen::gpu::DeviceRequesterClient::Made(const haylen::gpu::DeviceRequesterClient::VulkanDeviceOptions& options)> createVulkanDevice;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::gpu::DeviceRequesterClient::Request request(haylen::gpu::Api api, HaylenSink items) override {
        calls.emplace_back("request");
        if (answers.request) {
            return answers.request(api, items);
        }
        return {};
    }

    void answer(haylen::gpu::Api api, haylen::gpu::DeviceRequesterClient::Outcome outcome, std::string_view reason) override {
        calls.emplace_back("answer");
        if (answers.answer) {
            answers.answer(api, outcome, reason);
        }
    }

    [[nodiscard]] haylen::gpu::DeviceRequesterClient::Made createVulkanInstance(const haylen::gpu::DeviceRequesterClient::VulkanInstanceOptions& options) override {
        calls.emplace_back("createVulkanInstance");
        if (answers.createVulkanInstance) {
            return answers.createVulkanInstance(options);
        }
        return {};
    }

    [[nodiscard]] std::uint64_t getVulkanPhysicalDevice(std::uint64_t instance) override {
        calls.emplace_back("getVulkanPhysicalDevice");
        if (answers.getVulkanPhysicalDevice) {
            return answers.getVulkanPhysicalDevice(instance);
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::DeviceRequesterClient::Made createVulkanDevice(const haylen::gpu::DeviceRequesterClient::VulkanDeviceOptions& options) override {
        calls.emplace_back("createVulkanDevice");
        if (answers.createVulkanDevice) {
            return answers.createVulkanDevice(options);
        }
        return {};
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
