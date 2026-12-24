// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `affe27f396e602a3f46b6794b974326f989ec6c95f49a181024d639f2afe88a1`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/input/SettingsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.input.Settings`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeInputSettings final : public haylen::input::SettingsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(const haylen::input::SettingsClient::Values& values, HaylenOwner owner)> add;
        std::function<void(HaylenHandle values)> remove;
        std::function<haylen::input::SettingsClient::Values()> getValues;
        std::function<haylen::input::InputDevice()> getLastDevice;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(const haylen::input::SettingsClient::Values& values, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(values, owner);
        }
        return {};
    }

    void remove(HaylenHandle values) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(values);
        }
    }

    [[nodiscard]] haylen::input::SettingsClient::Values getValues() noexcept override {
        calls.emplace_back("getValues");
        if (answers.getValues) {
            return answers.getValues();
        }
        return {};
    }

    [[nodiscard]] haylen::input::InputDevice getLastDevice() noexcept override {
        calls.emplace_back("getLastDevice");
        if (answers.getLastDevice) {
            return answers.getLastDevice();
        }
        return {};
    }
};

} // namespace haylen::test
