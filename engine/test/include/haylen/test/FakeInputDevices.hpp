// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `9732196c61da80a85eabf7b2cf9db015ff75c2491fe9f39903ef6b7c686e2999`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/input/DevicesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.input.Devices`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeInputDevices final : public haylen::input::DevicesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::input::DeviceClient device, const haylen::input::DevicesClient::Description& description, HaylenOwner owner)> add;
        std::function<void(HaylenHandle device)> remove;
        std::function<void(HaylenHandle device, std::span<const HaylenInputDevicesValue> values)> write;
        std::function<void(HaylenHandle device, float low, float high, float seconds)> rumble;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(haylen::input::DeviceClient device, const haylen::input::DevicesClient::Description& description, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(device, description, owner);
        }
        return {};
    }

    void remove(HaylenHandle device) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(device);
        }
    }

    void write(HaylenHandle device, std::span<const HaylenInputDevicesValue> values) override {
        calls.emplace_back("write");
        if (answers.write) {
            answers.write(device, values);
        }
    }

    void rumble(HaylenHandle device, float low, float high, float seconds) override {
        calls.emplace_back("rumble");
        if (answers.rumble) {
            answers.rumble(device, low, high, seconds);
        }
    }
};

} // namespace haylen::test
