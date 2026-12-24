// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `eac477b439f9d98db5847a8e7167e8fb7a5baf0a0a48685f41fce435fe800fe5`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/gpu/DevicesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.gpu.Devices`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGpuDevices final : public haylen::gpu::DevicesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::gpu::Api api, haylen::gpu::DeviceFactoryClient factory, HaylenOwner owner)> add;
        std::function<void(HaylenHandle factory)> remove;
        std::function<void(HaylenSink apis)> listApis;
        std::function<bool(HaylenHandle factory, const haylen::gpu::DeviceFactoryClient::Options& options)> prepareUnder;
        std::function<haylen::gpu::GraphicsDeviceClient(HaylenHandle factory, const haylen::gpu::GraphicsDeviceClient::Surface& surface, const haylen::gpu::DeviceFactoryClient::Options& options)> createUnder;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::gpu::Api api, haylen::gpu::DeviceFactoryClient factory, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(api, factory, owner);
        }
        return {};
    }

    void remove(HaylenHandle factory) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(factory);
        }
    }

    void listApis(HaylenSink apis) override {
        calls.emplace_back("listApis");
        if (answers.listApis) {
            answers.listApis(apis);
        }
    }

    [[nodiscard]] bool prepareUnder(HaylenHandle factory, const haylen::gpu::DeviceFactoryClient::Options& options) override {
        calls.emplace_back("prepareUnder");
        if (answers.prepareUnder) {
            return answers.prepareUnder(factory, options);
        }
        return {};
    }

    [[nodiscard]] haylen::gpu::GraphicsDeviceClient createUnder(HaylenHandle factory, const haylen::gpu::GraphicsDeviceClient::Surface& surface, const haylen::gpu::DeviceFactoryClient::Options& options) override {
        calls.emplace_back("createUnder");
        if (answers.createUnder) {
            return answers.createUnder(factory, surface, options);
        }
        return {};
    }
};

} // namespace haylen::test
