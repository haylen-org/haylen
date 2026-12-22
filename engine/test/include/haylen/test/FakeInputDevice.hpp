// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `802b90d1688ceb2fb2aca06b79f3cdb25b6166200594e45c44c76926e4be2068`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/input/DeviceProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.input.Device`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeInputDevice final : public haylen::input::DeviceProvider {
  public:
    struct Answers {
        std::function<void(float low, float high, float seconds)> rumble;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void rumble(float low, float high, float seconds) override {
        calls.emplace_back("rumble");
        if (answers.rumble) {
            answers.rumble(low, high, seconds);
        }
    }
};

} // namespace haylen::test
