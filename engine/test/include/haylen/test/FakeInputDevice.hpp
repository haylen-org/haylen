// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `f709dc3abede2e781e5342a92158a157c514d6248ebd9b9f0e40742487275073`.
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
        std::function<void(const haylen::platform::Rumble& rumble)> rumble;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void rumble(const haylen::platform::Rumble& rumble) override {
        calls.emplace_back("rumble");
        if (answers.rumble) {
            answers.rumble(rumble);
        }
    }
};

} // namespace haylen::test
