// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `1d747a3048e9e3188550ad8c21386032ab1e5002a8c06a7b96a89695fd9e4cca`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/gpu/DeviceFactoryProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.gpu.DeviceFactory`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGpuDeviceFactory final : public haylen::gpu::DeviceFactoryProvider {
  public:
    struct Answers {
        std::function<bool(const haylen::gpu::DeviceFactoryClient::Options& options)> prepare;
        std::function<haylen::gpu::GraphicsDeviceClient(const haylen::gpu::GraphicsDeviceClient::Surface& surface, const haylen::gpu::DeviceFactoryClient::Options& options)> create;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool prepare(const haylen::gpu::DeviceFactoryClient::Options& options) override {
        calls.emplace_back("prepare");
        if (answers.prepare) {
            return answers.prepare(options);
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::GraphicsDeviceClient create(const haylen::gpu::GraphicsDeviceClient::Surface& surface, const haylen::gpu::DeviceFactoryClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(surface, options);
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
