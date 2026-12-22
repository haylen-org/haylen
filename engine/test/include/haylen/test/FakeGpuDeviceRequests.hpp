// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `fc30f9326ca74f32ea00493cf08d717e9d3fcab4f21c8287313220269460f4b9`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/gpu/DeviceRequestsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.gpu.DeviceRequests`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGpuDeviceRequests final : public haylen::gpu::DeviceRequestsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::gpu::DeviceRequesterClient requester, std::string_view name, HaylenOwner owner)> add;
        std::function<void(HaylenHandle requester)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::gpu::DeviceRequesterClient requester, std::string_view name, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(requester, name, owner);
        }
        return {};
    }

    void remove(HaylenHandle requester) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(requester);
        }
    }
};

} // namespace haylen::test
